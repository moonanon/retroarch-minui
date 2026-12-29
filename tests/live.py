#!/usr/bin/env python3
"""Runs the builds on a virtual 640x480 screen and drives them through RetroArch's command port.

    tests/live.py [name ...]     all the tests, or the ones named

JOBS sets how many run at once (4). FULL=linux tests the build for the Linux download instead of `full`. GPU=1 draws with the computer's own graphics driver, not in software.

Nothing appears on the desktop, and your own RetroArch settings are not read. Results are in build/live/<name>/.
"""
import concurrent.futures, json, os, pathlib, shutil, signal, socket, subprocess, sys, time

ROOT = pathlib.Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
LIVE = BUILD / "live"
FULL = os.environ.get("FULL", "full")
CORE = LIVE / "green_libretro.so"
SIZE = 640 * 480 * 3
BLACK, GREEN, DARK_GREEN = bytes([0, 0, 0]), bytes([0, 255, 0]), bytes([0, 121, 0])
WHITE, PANEL = bytes([255, 255, 255]), bytes([0x1C, 0x1C, 0x1C])
KEY_PAGE_UP, KEY_PAGE_DOWN = 104, 109  # L and R in a menu
KEY_SLASH, KEY_RIGHT_SHIFT = 53, 54  # X, which searches, and Select, which explains the selected entry


class Failure(Exception):
    pass


def check(ok, what):
    if not ok:
        raise Failure(what)


class Picture(bytes):
    """What is on the screen, as RGB."""
    width = 640


class RetroArch:
    """One RetroArch in its own headless compositor."""

    def __init__(self, name, build, menu, args=(), screen="wayland", size=(640, 480), battery=None, **settings):
        self.dir = LIVE / name
        shutil.rmtree(self.dir, ignore_errors=True)
        self.dir.mkdir(parents=True)
        self.shots = 0
        self.size = size
        self.spoken = self.dir / "spoken.txt"
        self.spoken.touch()
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.bind(("127.0.0.1", 0))
            self.port = s.getsockname()[1]
        cfg = {
            "menu_driver": menu, "video_driver": "gl", "video_fullscreen": "true", "video_vsync": "false",
            "network_cmd_enable": "true", "network_cmd_port": self.port,
            "quit_press_twice": "false",
            "confirm_quit": "false", "confirm_close": "false", "config_save_on_exit": "false",
            "menu_enable_widgets": "false", "video_font_enable": "false", "menu_timedate_enable": "false",
            "menu_battery_level_enable": "false", "ozone_collapse_sidebar": "true", "audio_driver": "null", "pause_nonactive": "false",
            "assets_directory": BUILD / "assets", "libretro_directory": LIVE,
            "check_firmware_before_loading": "false",
            # RetroArch reads the selected entry out with espeak, which is tests/bin/espeak here.
            "accessibility_enable": "true", "accessibility_narrator_speech_speed": "10", **settings,
        }
        (self.dir / "retroarch.cfg").write_text("".join(f'{k} = "{v}"\n' for k, v in cfg.items()))
        env = {**os.environ, "XDG_CONFIG_HOME": str(self.dir / "config"), "LP_NUM_THREADS": "2",
               "PATH": f"{ROOT}/tests/bin:{os.environ['PATH']}", "SPOKEN": str(self.spoken),
               "ASAN_OPTIONS": f"detect_leaks=0:quarantine_size_mb=8:log_path={self.dir}/asan"}
        if os.environ.get("GPU") != "1":
            env.update(LIBGL_ALWAYS_SOFTWARE="1", VK_LOADER_DRIVERS_SELECT="*lvp*")
        env.pop("DISPLAY", None)
        self.log = open(self.dir / "log.txt", "wb")
        program = [str(BUILD / (FULL if build == "full" else build) / "retroarch")]
        if battery is not None:
            program = ["bwrap", "--dev-bind", "/", "/", "--bind", str(self.power(battery)), "/sys/class/power_supply", "--", *program]
        self.proc = subprocess.Popen(
            ["dbus-run-session", f"--config-file={ROOT}/tests/bus.conf", "--", str(ROOT / "tests/screen.py"), str(self.dir), f"minui-{name}-{os.getpid()}", "%dx%d" % size, screen,
             *program, "--verbose", "--config", str(self.dir / "retroarch.cfg"), *map(str, args)],
            env=env, stdout=self.log, stderr=self.log, stdin=subprocess.DEVNULL, start_new_session=True)
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.settimeout(0.3)

    def power(self, battery):
        """What stands in for /sys/class/power_supply: battery is a status and a percentage, or empty for a computer without one."""
        folder = self.dir / "power"
        folder.mkdir()
        if battery:
            (folder / "BAT0").mkdir()
            for name, text in (("type", "Battery"), ("status", battery[0]), ("capacity", battery[1])):
                (folder / "BAT0" / name).write_text(f"{text}\n")
        return folder

    def __enter__(self):
        deadline = time.time() + 30
        while time.time() < deadline:
            if self.ask("VERSION"):
                time.sleep(1.5)
                return self
            if self.proc.poll() is not None:
                break
            time.sleep(0.2)
        self.stop()
        raise Failure("RetroArch did not start")

    def __exit__(self, *_):
        self.stop()

    def stop(self):
        if self.proc.poll() is None:
            os.killpg(self.proc.pid, signal.SIGKILL)
            self.proc.wait()
        self.log.close()

    def send(self, command, wait=0.4):
        self.sock.sendto(command.encode(), ("127.0.0.1", self.port))
        time.sleep(wait)

    def select(self, command):
        """Presses a menu button and returns what RetroArch reads out for it: title, entry and value, or only the last two."""
        before = len(self.spoken.read_bytes())
        self.send(command, 0)
        return self.heard(before, command)

    def point(self, *lines, wait=0.6):
        """Moves the mouse or a finger: lines as in screen.py."""
        (self.dir / "keys.new").write_text("\n".join(lines) + "\n")
        (self.dir / "keys.new").rename(self.dir / "keys")
        deadline = time.time() + 5
        while (self.dir / "keys").exists() and time.time() < deadline:
            time.sleep(0.02)
        time.sleep(wait + sum(float(line.split()[1]) for line in lines if line.startswith("wait")))

    def key(self, code):
        """The same for a key of the keyboard."""
        before = len(self.spoken.read_bytes())
        (self.dir / "keys.new").write_text(f"{code}\n")
        (self.dir / "keys.new").rename(self.dir / "keys")
        text = self.heard(before, f"key {code}")
        time.sleep(0.2)  # until screen.py has let go of it
        return text

    def find(self, name, tries=60):
        """Goes down to an entry."""
        for _ in range(tries):
            entry = self.select("MENU_DOWN")
            if name in entry:
                return entry
        raise Failure(f"no {name}")

    def heard(self, before, what):
        deadline = time.time() + 4
        while time.time() < deadline:
            text = self.spoken.read_bytes()[before:]
            if text.endswith(b"\0"):
                time.sleep(0.03)  # the button has to be seen as released before the next one
                return text.split(b"\0")[-2].decode().strip()
            time.sleep(0.01)
        raise Failure(f"nothing was read out after {what}")

    def ask(self, command):
        try:
            self.sock.sendto(command.encode(), ("127.0.0.1", self.port))
            return self.sock.recv(4096).decode()
        except OSError:
            return ""

    def alive(self, when):
        for _ in range(20):
            if self.ask("VERSION"):
                return
        raise Failure(f"no answer {when}")

    def wait_log(self, text, count, when, seconds=10):
        """Waits until the log has the text this many times. GET_STATUS would do, but crashes RetroArch without a game."""
        for _ in range(seconds * 10):
            found = (self.dir / "log.txt").read_text(errors="replace").count(text)
            if found >= count:
                return
            time.sleep(0.1)
        raise Failure(f"{text!r} seen {found} times, not {count}, {when}")

    def pixels(self, wait=0.5):
        """What is on the screen, and a PNG of it."""
        time.sleep(wait)
        for _ in range(50):
            files = sorted(self.dir.glob("screen-*.rgb"))
            try:
                raw = Picture(files[-1].read_bytes())
                raw.width = self.size[0]
                if len(raw) == self.size[0] * self.size[1] * 3:
                    break
            except (IndexError, OSError):
                pass
            time.sleep(0.1)
        else:
            raise Failure("nothing was recorded")
        self.shots += 1
        path = self.dir / f"shot-{self.shots}.png"
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % self.size,
                        "-i", "-", path], input=raw, check=True)
        return raw, path

    def memory(self):
        """Resident memory of RetroArch in MB."""
        for p in pathlib.Path("/proc").glob("[0-9]*"):
            try:
                if str(self.dir / "retroarch.cfg").encode() in (p / "cmdline").read_bytes() and \
                        (p / "comm").read_text().strip() == "retroarch":
                    return int(next(l for l in (p / "status").read_text().splitlines() if l.startswith("VmRSS")).split()[1]) / 1024
            except (OSError, StopIteration):
                pass
        raise Failure("RetroArch is not running")

    def quit(self):
        self.send("QUIT", 0)
        try:
            self.proc.wait(15)
        except subprocess.TimeoutExpired:
            raise Failure("it did not quit")
        check("Successfully activated service" not in (self.dir / "log.txt").read_text(errors="replace"),
              "a desktop service was started, which can break the real desktop (tests/bus.conf)")
        reports = list(self.dir.glob("asan*"))
        check(not reports, f"AddressSanitizer: {reports}")
        text = (self.dir / "log.txt").read_text(errors="replace")
        check("Segmentation" not in text and "core dumped" not in text, "it crashed on the way out")


def expect(ra, colour, when):
    """The whole screen turns this colour within 5 seconds and stays so. New windows fade in, so not at once."""
    whole = colour * (SIZE // 3)
    for _ in range(10):
        if ra.pixels()[0] == whole:
            break
    raw, path = ra.pixels()
    check(raw == whole, f"the screen is not {colour.hex()} {when}: {path}")


def pixel(raw, x, y):
    at = (y * raw.width + x) * 3
    return raw[at:at + 3]


def expect_menu(ra, when):
    """The menu covers the whole screen within 5 seconds: its title at the top, a hint at the bottom right, black beside and below it."""
    for _ in range(10):
        raw, path = ra.pixels()
        if pixel(raw, 32, 50) == PANEL and pixel(raw, 610, 430) == PANEL and pixel(raw, 40, 430) == BLACK \
                and raw[460 * 640 * 3:] == BLACK * (640 * 20):
            return raw, path
    raise Failure(f"no menu on the screen {when}: {path}")


def over_game(name, build, driver="gl", **settings):
    """DRV-1, 3 and 8: the menu starts, covers a running game and goes away again."""
    with RetroArch(name, build, "minui", args=["-L", CORE], video_driver=driver, **settings) as ra:
        expect(ra, GREEN, "in the game")
        ra.send("MENU_TOGGLE")
        expect_menu(ra, "over the game")
        ra.send("MENU_TOGGLE")
        expect(ra, GREEN, "back in the game")
        ra.quit()
        return "game, menu, game"


def same(menu, downs):
    """DRV-2: another driver looks the same with and without minui built in.

    downs leads to a page without folder names: long ones scroll, so two pictures of them never match."""
    shots = []
    for build in ("without", "full"):
        with RetroArch(f"{menu}-{build}", build, menu) as ra:
            shots.append(ra.pixels(2))
            for _ in range(downs):
                ra.send("MENU_DOWN")
            ra.send("MENU_B")
            shots.append(ra.pixels(2))
            ra.quit()
    check(any(shots[0][0]), "nothing was drawn")
    check(shots[0][0] != shots[1][0], "the menu did not react")
    check(shots[0][0] == shots[2][0], f"first screens differ: {shots[0][1]} {shots[2][1]}")
    check(shots[1][0] == shots[3][0], f"second screens differ: {shots[1][1]} {shots[3][1]}")
    return "two screens identical"


def fullscreen():
    """DRV-4: the context is torn down and rebuilt."""
    # On Wayland, Mesa hangs on the virtual screen after a few toggles, whichever menu is used.
    with RetroArch("fullscreen", "asan", "minui", args=["-L", CORE], screen="x11") as ra:
        ra.send("MENU_TOGGLE")
        sizes = []
        for i in range(20):
            for attempt in range(3): # a command sent just after a reset can be dropped
                ra.send("FULLSCREEN_TOGGLE", 0)
                try:
                    ra.wait_log("[GL] Found GL context", i + 2, f"after toggle {i + 1}", 2)
                    break
                except Failure:
                    ra.alive(f"after toggle {i + 1}")
                    if attempt == 2:
                        raise
            ra.alive(f"after toggle {i + 1}")
            time.sleep(0.3)
            sizes.append(ra.memory())
        expect_menu(ra, "after 20 toggles")
        ra.send("MENU_TOGGLE")
        expect(ra, GREEN, "back in the game")
        ra.quit()
        return steady(sizes, "20 toggles")


def games(name="games", menu="minui"):
    """DRV-4: a game is loaded and closed, repeatedly."""
    with RetroArch(name, "asan", menu, args=["-L", CORE]) as ra:
        sizes = []
        for i in range(10):
            ra.wait_log("green: on", i + 1, f"in round {i + 1}")
            expect(ra, GREEN, f"in the game, round {i + 1}")
            ra.send("MENU_TOGGLE")
            expect_menu(ra, f"over the game, round {i + 1}")
            ra.send("MENU_TOGGLE")
            ra.send("CLOSE_CONTENT", 0) # RetroArch ignores it while a menu is open
            ra.wait_log("green: off", i + 1, f"in round {i + 1}")
            expect_menu(ra, f"after closing, round {i + 1}")
            sizes.append(ra.memory())
            if i < 9:
                ra.send(f"LOAD_CORE {CORE}")
                # B is OK and A is Back unless swapped. Into Load Core and back, so that Start Core comes first.
                for key in ("MENU_B", "MENU_A", "MENU_B"):
                    ra.send(key)
        ra.quit()
        return steady(sizes, "10 rounds")


def steady(sizes, what):
    half = sizes[len(sizes) // 2]
    check(sizes[-1] - half < 15, f"memory grew in the second half: {half:.0f} to {sizes[-1]:.0f} MB")
    return f"{what}, {half:.0f} MB half way, {sizes[-1]:.0f} MB at the end"


def rows(raw, y0, y1, background):
    """The columns with anything on them between two heights."""
    return [x for x in range(raw.width) if any(pixel(raw, x, y) not in background for y in range(y0, y1))]


def measured():
    """LOOK-1 and LOOK-2, on the main menu, where a description takes the second row."""
    with RetroArch("measured", "full", "minui") as ra:
        raw, path = expect_menu(ra, "at the start")
        ra.quit()
    lit = [y for y in range(480) if raw[y * 1920:(y + 1) * 1920] != BLACK * 640]
    check(lit[0] == 20, f"the title starts at {lit[0]}, not 20: {path}")
    check(not any(raw[y * 1920 + x * 3:y * 1920 + x * 3 + 3] != BLACK for y in range(480) for x in (*range(20), *range(620, 640))),
          f"something is in the 20 px margins: {path}")
    title = [y for y in range(480) if pixel(raw, 60, y) in (PANEL, WHITE) and y < 80]
    check((title[0], title[-1]) == (20, 79), f"the title is from {title[0]} to {title[-1]}: {path}")
    pill = [y for y in range(80, 480) if pixel(raw, 40, y) == WHITE]
    check(pill[0] == 80 and 119 in pill, f"the pill is not from 80 to 119: {path}")
    # Half-circle ends: as wide as the pill at its middle, 20 px less at its top on each side.
    middle = [x for x in range(640) if pixel(raw, x, 81) == WHITE], [x for x in range(640) if pixel(raw, x, 118) == WHITE]
    ends = rows(raw, 95, 105, (BLACK,))
    check(ends[0] == 20, f"the pill starts at {ends[0]}: {path}")
    for edge in middle:
        check(12 <= edge[0] - ends[0] <= 20 and 12 <= ends[-1] - edge[-1] <= 20, f"the pill's ends are not round: {path}")
    text = [x for x in range(ends[0] + 8, ends[-1] - 8) if any(sum(pixel(raw, x, y)) < 200 for y in range(92, 112))]
    left, right = text[0] - ends[0], ends[-1] + 1 - text[-1] - 1
    check(11 <= left <= 15 and 11 <= right <= 15, f"{left} and {right} px beside the name, not about 12: {path}")
    for n in range(2, 8):
        check(rows(raw, 80 + n * 40, 120 + n * 40, (BLACK,)), f"row {n + 1} is empty: {path}")
    return f"title 20-79, pill 80-119 from 20 to {ends[-1]}, eight rows"


def write_playlist(folder, name, games):
    folder.mkdir(exist_ok=True)
    items = []
    for game in games:
        path = folder / f"{game}.green"
        path.touch()
        items.append({"path": str(path), "label": game, "core_path": str(CORE), "core_name": "Green",
                      "crc32": "DETECT", "db_name": f"{name}.lpl"})
    (folder / f"{name}.lpl").write_text(json.dumps({"version": "1.5", "default_core_path": str(CORE),
                                                    "default_core_name": "Green", "items": items}, ensure_ascii=False))


GAMES = [f"{letter}{n} Game" for letter in "ABCDEFGH" for n in range(4)]


def fonts():
    """LOOK-3: with the second font there, these screens differ from the ones without it. Look at the pictures too."""
    shots = []
    lists = LIVE / "font-playlists"
    lists.mkdir(exist_ok=True)
    write_playlist(lists, "Test - Names", ["Plain Name", "ゼルダの伝説 神々のトライフォース", "Zażółć gęślą jaźń", "Pokémon – Édition Rouge"])

    def screen(language, code, assets):
        with RetroArch(f"fonts-{language}-{assets.name}", "full", "minui", user_language=code, assets_directory=assets,
                       playlist_directory=lists) as ra:
            if language == "names":
                ra.select("MENU_LEFT")
            shot = ra.pixels(1)
            ra.quit()
            return shot

    bare = LIVE / "assets-one-font"
    shutil.rmtree(bare, ignore_errors=True)
    bare.mkdir()
    (bare / "minui").symlink_to(ROOT / "assets/minui")
    jobs = [(n, c, a) for n, c in (("japanese", 1), ("polish", 14), ("russian", 9), ("names", 0)) for a in (BUILD / "assets", bare)]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        shots = list(pool.map(lambda j: screen(*j), jobs))
    for (name, _, _), two, one in zip(jobs[::2], shots[::2], shots[1::2]):
        check(two[0] != one[0], f"the second font is not used: {two[1]}")
    return "look at " + " ".join(str(p.relative_to(ROOT)) for _, p in shots[::2])


def fonts_small():
    """LOOK-3 without FreeType, as on PaperPlane: letters are as large as with it, and tall ones are whole."""
    lists = LIVE / "small-font-playlists"
    lists.mkdir(exist_ok=True)
    write_playlist(lists, "Names", ["1 Plain Name", "É", "Ș", "4 Pokémon"])

    def boxes(build):
        with RetroArch(f"fonts-{build}", build, "minui", playlist_directory=lists, menu_show_sublabels="false") as ra:
            ra.select("MENU_LEFT")
            raw, path = ra.pixels(1)
            ra.quit()
        result = []
        for y in (120, 160, 200):
            across = rows(raw, y, y + 40, (BLACK,))
            down = [n for n in range(y, y + 40) if any(pixel(raw, x, n) != BLACK for x in range(across[0], across[-1] + 1))]
            result.append((across[0], down[0], across[-1], down[-1]))
        return result, path

    (full, _), (small, path) = boxes("full"), boxes("small")
    check(all(abs(a - b) <= most for one, two in zip(full, small) for a, b, most in zip(one, two, (4, 1, 4, 1))), f"{small} without FreeType, {full} with it: {path}")
    return f"as with FreeType, {path.relative_to(ROOT)}"


def values():
    """LOOK-4: a gap between every name and its value, however long both are."""
    long = "/a/very/long/folder/name/that/does/not/fit/beside/anything/at/all/and/then/some/more"
    with RetroArch("values", "full", "minui", system_directory=long, screenshot_directory=long,
                   menu_show_sublabels="false") as ra:
        ra.select("MENU_RIGHT")
        for _ in range(40):
            if ra.select("MENU_DOWN").startswith("Directory"):
                break
        else:
            raise Failure("Directory is not in Settings")
        ra.select("MENU_B")
        raw, path = ra.pixels(1)
        ra.quit()
    narrowest = 640
    for n in range(1, 8):  # the first is selected, so its pill and panel are in the way
        lit = rows(raw, 84 + n * 40, 116 + n * 40, (BLACK,))
        check(lit and 30 <= lit[0] <= 36, f"row {n + 1} does not start at the margin: {path}")
        check(lit[-1] < 612, f"row {n + 1} goes past the margin: {path}")
        gaps = [b - a for a, b in zip(lit, lit[1:])]
        narrowest = min(narrowest, max(gaps))
    check(narrowest >= 16, f"only {narrowest} px between a name and its value: {path}")
    return f"at least {narrowest} px between name and value"


def tabs(name, build):
    """NAV-4: every category with right, round to the first, and left from there to the last."""
    lists = LIVE / f"{name}-playlists"
    lists.mkdir(exist_ok=True)
    write_playlist(lists, "Maker - Alpha", ["One"])
    write_playlist(lists, "Maker - Beta", ["Two"])
    with RetroArch(name, build, "minui", playlist_directory=lists) as ra:
        first = ra.select("MENU_RIGHT")
        check(first.startswith("Settings"), f"the second tab is {first!r}")
        seen = [first]
        for _ in range(20):
            seen.append(ra.select("MENU_RIGHT"))
            if seen[-1].startswith("Main Menu"):
                break
        else:
            raise Failure(f"never back at the first tab: {seen}")
        for title in ("History", "Favorites", "Import Content"):
            check(any(s.startswith(title) for s in seen), f"no {title} in {seen}")
        check("One" in seen[-3] and "Two" in seen[-2], f"the playlists are not last: {seen}")
        last = ra.select("MENU_LEFT")
        check(last == seen[-2], f"left from the first tab gives {last!r}, not {seen[-2]!r}")
        shot = ra.pixels(1)[1]
        ra.send("MENU_A") # nothing is read out for it at the top level
        back = ra.select("MENU_RIGHT")
        check(back.startswith("Settings"), f"right of where back at the top level goes is {back!r}")
        ra.quit()
    return f"{len(seen)} tabs, {shot.relative_to(ROOT)}"


def navigation():
    """NAV-2: rows are kept when coming back, and pages and letters are jumped by."""
    lists = LIVE / "navigation-playlists"
    lists.mkdir(exist_ok=True)
    write_playlist(lists, "Letters", GAMES)
    with RetroArch("navigation", "full", "minui", playlist_directory=lists, rgui_browser_directory=lists,
                   menu_swap_scroll_buttons="true") as ra:
        ra.select("MENU_RIGHT")
        for _ in range(3):
            row = ra.select("MENU_DOWN")
        ra.select("MENU_B")
        ra.select("MENU_DOWN")
        back = ra.select("MENU_A")
        check(back == f"Settings {row}", f"left from {row!r}, back at {back!r}")
        check(ra.select("MENU_UP") != row, "up does nothing")

        ra.select("MENU_LEFT")
        ra.select("MENU_LEFT")
        here = ra.select("MENU_DOWN")
        check(here == GAMES[1], f"the second game is {here!r}")
        jumps = [ra.key(KEY_PAGE_DOWN) for _ in range(3)]
        check(jumps == ["B0 Game", "C0 Game", "D0 Game"], f"letters forward: {jumps}")
        jumps = [ra.key(KEY_PAGE_UP) for _ in range(2)]
        check(jumps == ["C0 Game", "B0 Game"], f"letters back: {jumps}")
        raw, path = ra.pixels(1)
        check(any(pixel(raw, 24, y) == WHITE for y in range(80, 400)), f"the selection is off the screen: {path}")

        # A list without tabs or values, the files: right goes a page down and left a page up.
        ra.send("MENU_A")
        ra.select("MENU_RIGHT")
        ra.select("MENU_LEFT")
        ra.select("MENU_DOWN")
        ra.select("MENU_B")
        top = ra.select("MENU_B")
        page = ra.select("MENU_RIGHT")
        check(top.split(" ", 1)[-1] != page, f"right goes from {top!r} to {page!r}")
        up = ra.select("MENU_LEFT")
        check(top.endswith(up.split(" ")[-1]), f"left goes from {page!r} to {up!r}, not {top!r}")
        raw, path = ra.pixels(1)
        check(pixel(raw, 24, 100) == WHITE, f"the first row is not selected and at the top: {path}")
        ra.quit()
    return "rows kept, letters and pages jumped"


def play():
    """The goal of Phase 2: a game is found in a playlist, started, configured and left, all from the menu."""
    lists = LIVE / "play-playlists"
    lists.mkdir(exist_ok=True)
    write_playlist(lists, "Maker - Console", GAMES)
    with RetroArch("play", "full", "minui", playlist_directory=lists) as ra:
        heard = ra.select("MENU_LEFT")
        check(GAMES[0] in heard, f"the playlist starts with {heard!r}")
        ra.select("MENU_DOWN")
        heard = ra.select("MENU_B")
        check("Run" in heard, f"the game's menu starts with {heard!r}")
        ra.send("MENU_B")
        ra.wait_log("green: on", 1, "after Run")
        expect(ra, GREEN, "in the game")
        ra.send("MENU_TOGGLE")
        expect_menu(ra, "over the game")
        for _ in range(30):
            if "Core Options" in ra.select("MENU_DOWN"):
                break
        else:
            raise Failure("no Core Options in the Quick Menu")
        heard = ra.select("MENU_B")
        for _ in range(4):
            if "Shade" in heard:
                break
            heard = ra.select("MENU_DOWN")
        check("bright" in heard, f"the option is {heard!r}")
        heard = ra.select("MENU_RIGHT")
        check("dark" in heard, f"right turns the option into {heard!r}")
        shot = ra.pixels(1)[1]
        ra.send("MENU_TOGGLE")
        expect(ra, DARK_GREEN, "in the darker game")
        ra.quit()
    return f"found, started and configured, {shot.relative_to(ROOT)}"


def drivers():
    """DRV-3: the same screens whichever graphics API is used, but for rounding at the edges of letters and pills."""
    def screens(driver):
        with RetroArch(f"drivers-{driver}", "full", "minui", video_driver=driver) as ra:
            shots = [ra.pixels(1)]
            ra.select("MENU_RIGHT")
            shots.append(ra.pixels(1))
            ra.quit()
            return shots

    names = ("gl", "glcore", "vulkan")
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        reference, *others = pool.map(screens, names)
    worst = 0
    for name, shots in zip(names[1:], others):
        for (a, _), (b, path) in zip(reference, shots):
            worst = max(worst, sum(abs(x - y) > 24 for x, y in zip(a, b)) / SIZE)
            check(worst < 0.002, f"{worst:.2%} of the picture differs under {name}: {path}")
    return f"at most {worst:.3%} differs"


# What XMB's extra entries are about: things minui does not draw.
XMB_ONLY = ("Screensaver Animation", "Content Specific Icons", "Playlist Entry Index", "Menu xmb")


def walk(menu):
    """What RetroArch reads out on every tab and on every page of Settings."""
    pages = {}

    def page(ra, first):
        entries = [first]
        for _ in range(150):
            entry = ra.select("MENU_DOWN")
            if first.endswith(entry):
                return [e.replace(f"walk-{menu}", "walk").replace(str(ra.port), "PORT") for e in entries]
            entries.append(entry)
        raise Failure(f"no end to the list that starts with {first!r}")

    with RetroArch(f"walk-{menu}", "full", menu, menu_show_advanced_settings="true") as ra:
        ra.select("MENU_RIGHT")
        home = ra.select("MENU_LEFT")
        pages["Main Menu"] = page(ra, home)
        settings = page(ra, ra.select("MENU_RIGHT"))
        pages["Settings"] = settings
        for i, entry in enumerate(settings):
            if i:
                ra.select("MENU_DOWN")
            pages[entry] = page(ra, ra.select("MENU_B"))
            ra.select("MENU_A")
        ra.quit()
    return pages


def same_entries():
    """NAV-1: everything XMB has on those pages is here too, but for what is left out on purpose."""
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        xmb, minui = pool.map(walk, ("xmb", "minui"))
    (LIVE / "walk.json").write_text(json.dumps({"xmb": xmb, "minui": minui}, indent=1, ensure_ascii=False))
    check(list(xmb) == list(minui), f"other pages: {set(xmb) ^ set(minui)}")
    missing = [(p, e) for p in xmb for e in xmb[p] if e not in minui[p] and not any(w in e for w in XMB_ONLY)]
    check(not missing, f"not in minui: {missing}")
    return f"{len(minui)} pages, {sum(map(len, minui.values()))} entries, XMB has {sum(map(len, xmb.values()))}"


def area(raw, x0, y0, x1, y1):
    """The pixels of a part of the screen."""
    return b"".join(raw[(y * raw.width + x0) * 3:(y * raw.width + x1) * 3] for y in range(y0, y1))


def moves(ra, y0, y1):
    """Whether this part of the screen changes within 6 seconds."""
    first = area(ra.pixels(0.5)[0], 0, y0, 640, y1)
    return any(area(ra.pixels(0.5)[0], 0, y0, 640, y1) != first for _ in range(8))


def scrolling():
    """LOOK-5 and LOOK-9: long names and descriptions move while selected, and nothing else does."""
    lists = LIVE / "scrolling-playlists"
    lists.mkdir(exist_ok=True)
    name = "A Very Long Name of a Game That Goes On and On Until It Is Off the Screen"
    write_playlist(lists, "Long", [f"1 {name}", "2 Short", f"3 {name}"])
    with RetroArch("scrolling", "full", "minui", playlist_directory=lists, menu_show_sublabels="false") as ra:
        ra.select("MENU_LEFT")
        check(moves(ra, 80, 120), "the selected long name does not scroll")
        check(not moves(ra, 160, 200), "a long name scrolls without being selected")
        raw, path = ra.pixels()
        lit = rows(raw, 160, 200, (BLACK,))
        check(500 < lit[-1] < 612, f"the long name ends at {lit[-1]}: {path}")
        ra.select("MENU_DOWN")
        check(not moves(ra, 80, 200), "names scroll while a short one is selected")
        ra.quit()
    with RetroArch("scrolling-text", "full", "minui") as ra:
        check(rows(ra.pixels(1)[0], 125, 155, (BLACK,)), "no description")
        check(not moves(ra, 80, 160), "a short description scrolls")
        ra.select("MENU_RIGHT")
        ra.find("Video")
        ra.select("MENU_B")
        ra.find("Auto-Shader Delay")
        raw, path = ra.pixels(0.5)
        y = next(y for y in range(80, 400, 40) if pixel(raw, 24, y + 20) == WHITE)
        check(moves(ra, y + 40, y + 80), f"a long description does not scroll: {path}")
        ra.quit()
    with RetroArch("scrolling-off", "full", "minui", menu_show_sublabels="false") as ra:
        raw, path = ra.pixels(1)
        starts = [any(pixel(raw, x, y) == WHITE for x in range(30, 60) for y in range(125 + n * 40, 155 + n * 40)) for n in range(7)]
        check(all(starts), f"a row is empty or dim with descriptions off: {path}")
        ra.quit()
    return "only what is selected and too long"


def status():
    """LOOK-6: the clock and the battery, each only if there is one."""
    on = {"menu_timedate_enable": "true", "menu_battery_level_enable": "true", "menu_timedate_style": 15}

    def shot(name, battery, **settings):
        with RetroArch(f"status-{name}", "full", "minui", battery=battery, **settings) as ra:
            result = ra.pixels(3)
            ra.quit()
            return result

    jobs = {"level": (("Discharging", 75), on), "charging": (("Charging", 75), on), "none": ((), on),
            "no-clock": (("Discharging", 75), {**on, "menu_timedate_enable": "false"}),
            "off": (("Discharging", 75), {})}
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        shots = dict(zip(jobs, pool.map(lambda j: shot(j[0], j[1][0], **j[1][1]), jobs.items())))

    def left(name):
        lit = [x for x in rows(shots[name][0], 45, 55, (BLACK,)) if x > 400]
        return lit[0] if lit else None

    def level(name):
        return sum(pixel(shots[name][0], x, 45) == WHITE for x in range(573, 599))

    paths = {name: path for name, (_, path) in shots.items()}
    check(475 <= left("level") <= 485, f"the pill starts at {left('level')}: {paths['level']}")
    check(level("level") == 18, f"75% of 24 px is drawn as {level('level')}: {paths['level']}")
    check(0 < level("charging") < 10, f"no bolt in place of the level: {paths['charging']}")
    check(left("none") > left("level") + 30, f"room is kept for a battery that is not there: {paths['none']}")
    check(left("no-clock") == 550, f"the battery alone starts at {left('no-clock')}: {paths['no-clock']}")
    check(left("off") is None, f"something is drawn with both off: {paths['off']}")
    return "clock and battery, " + str(paths["charging"].relative_to(ROOT))


def hints():
    """LOOK-7: the letters follow the setting that swaps OK and Cancel, and Back is only there where it does something."""
    def shots(swapped):
        with RetroArch(f"hints-{swapped}", "full", "minui", menu_swap_ok_cancel_buttons=swapped) as ra:
            first = ra.pixels(1)
            ra.select("MENU_RIGHT")
            second = ra.pixels(1)
            ra.quit()
            return first, second

    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        b_is_ok, a_is_ok = pool.map(shots, ("true", "false"))
    for (raw, path), _ in (b_is_ok, a_is_ok):
        check(not rows(raw, 401, 459, (BLACK,))[0] < 500, f"more than OK on the first tab: {path}")
    buttons = [[area(raw, x, 410, x + 40, 450) for x in (380, 515)] for _, (raw, _) in (b_is_ok, a_is_ok)]
    check(buttons[0][0] != buttons[0][1], f"both buttons are the same: {b_is_ok[1][1]}")
    check(buttons[0] == buttons[1][::-1], f"the letters are not swapped: {b_is_ok[1][1]} {a_is_ok[1][1]}")
    return "A and B change places"


def sizes():
    """LOOK-8: everything is in proportion on other screens. Look at the pictures too."""
    def measure(size):
        with RetroArch("sizes-%dx%d" % size, "full", "minui", size=size, menu_timedate_enable="true") as ra:
            raw, path = ra.pixels(3)
            ra.key(KEY_SLASH)
            ra.pixels(1)
            ra.quit()
        scale = min(size[0] / 640, size[1] / 480)
        px = lambda n: round(n * scale)
        lit = [y for y in range(size[1]) if any(raw[y * size[0] * 3:(y + 1) * size[0] * 3])]
        check(abs(lit[0] - px(20)) <= 1 and abs(size[1] - 1 - lit[-1] - px(20)) <= 1, f"{lit[0]} px above, {size[1] - 1 - lit[-1]} below: {path}")
        across = rows(raw, px(45), px(55), (BLACK,))
        check(abs(across[0] - px(20)) <= 1 and abs(size[0] - 1 - across[-1] - px(20)) <= 1, f"the top is from {across[0]} to {across[-1]}: {path}")
        # Above and below the name, whose letters are in the way in between.
        pill = [y for y in range(px(80) - 2, px(125)) if pixel(raw, px(40), y) == WHITE]
        check(abs(pill[0] - px(80)) <= 1 and abs(pill[-1] - px(120) + 1) <= 1, f"the pill is from {pill[0]} to {pill[-1]}: {path}")
        return path

    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        paths = list(pool.map(measure, [(640, 480), (720, 720), (1280, 720), (1920, 1080)]))
    return "look at " + " ".join(str(p.parent.relative_to(ROOT)) for p in paths)


def messages():
    """LOOK-10 and NAV-3: a help text, a long one and the prompt for a button are shown and go away again."""
    with RetroArch("messages", "asan", "minui", menu_show_sublabels="false") as ra:  # which would scroll
        def panel():
            """The top and bottom of the panel, with nothing of the list beside it."""
            raw, path = ra.pixels(1)
            lit = [y for y in range(81, 400) if pixel(raw, 100, y) != BLACK]
            check(lit and lit[-1] - lit[0] == len(lit) - 1, f"no panel, or the list is still there: {path}")
            check(any(pixel(raw, x, y) == WHITE for x in range(200, 440) for y in range(lit[0], lit[-1])), f"no text: {path}")
            check(not rows(raw, 81, lit[0], (BLACK,)), f"something is above the panel: {path}")
            return lit[0], lit[-1], raw

        ra.select("MENU_RIGHT")
        ra.find("Input")
        ra.select("MENU_B")
        before = ra.pixels(1)[0]
        ra.key(KEY_RIGHT_SHIFT)
        top, bottom, raw = panel()
        check(pixel(raw, 610, 430) == PANEL and pixel(raw, 440, 430) == BLACK, "BACK is not the only hint")
        ra.send("MENU_A")
        check(ra.pixels(1)[0] == before, "the list is not as it was before the message")
        ra.select("MENU_B")
        ra.select("MENU_B")
        ra.find("B Button")
        ra.send("MENU_B")
        time.sleep(0.5)
        _, _, raw = panel()
        check(not rows(raw, 401, 480, (BLACK,)), "there are hints while a button is asked for")
        time.sleep(4)
        raw, path = ra.pixels(1)
        check(pixel(raw, 610, 430) == PANEL and any(pixel(raw, 24, y) == WHITE for y in range(80, 400)), f"no list after the prompt: {path}")
        ra.quit()
    return f"the longest from {top} to {bottom}"


def keyboard():
    """LOOK-10 and NAV-3: a game is searched for with the buttons alone, and a long text stays in its field."""
    lists = LIVE / "keyboard-playlists"
    lists.mkdir(exist_ok=True)
    write_playlist(lists, "Letters", GAMES)
    with RetroArch("keyboard", "asan", "minui", playlist_directory=lists) as ra:
        def press(*buttons):
            for button in buttons:
                ra.send(f"MENU_{button}", 0.15)

        def selected(x, y):
            raw, path = ra.pixels(0.7)
            check(pixel(raw, x - 20, y) == WHITE, f"the key at {x},{y} is not selected: {path}")
            return raw, path

        ra.select("MENU_LEFT")
        ra.key(KEY_SLASH)
        selected(44, 189)
        press(*["DOWN"] * 3, *["RIGHT"] * 4)
        _, shot = selected(264, 357)
        press("B", "B", "A")  # b, b and one taken back
        press(*["UP"] * 3, *["LEFT"] * 4, "B", "DOWN", *["RIGHT"] * 10)  # 1, then OK
        selected(594, 245)
        press("B")
        found = [ra.select("MENU_DOWN") for _ in range(2)]  # RetroArch filters from two characters on
        check(all("B1 Game" in f for f in found), f"searching for b1 finds {found}")
        ra.send("MENU_A")
        found = [ra.select("MENU_DOWN") for _ in range(2)]
        check(found[0] != found[1], f"back does not end the search: {found}")
        ra.key(KEY_SLASH)
        press("LEFT", *["B"] * 60)  # off OK, where it was left
        raw, path = ra.pixels(1)
        inside = [x for x in range(640) if any(pixel(raw, x, y)[0] > 128 for y in range(100, 142))]
        check(inside[0] >= 38 and 540 < inside[-1] <= 602, f"the text goes from {inside[0]} to {inside[-1]}: {path}")
        ra.quit()
    return f"found with the buttons, {shot.relative_to(ROOT)}"


MOUSE_LEFT, MOUSE_RIGHT = 272, 273


def click(x, y, button=MOUSE_LEFT, held=0.1):
    return f"move {x} {y}", "wait 0.1", f"button {button} 1", f"wait {held}", f"button {button} 0"


def tap(x, y, held=0.1):
    return f"touch {x} {y}", f"wait {held}", "lift"


def swipe(x, y, to_x, to_y):
    """With the mouse, as RetroArch treats a finger the same. Only under Xwayland: on Wayland the virtual screen is
    0 mm wide, which makes the distance that RetroArch takes for a swipe endless."""
    steps = [f"move {x + (to_x - x) * i // 6} {y + (to_y - y) * i // 6}" for i in range(1, 7)]
    return (f"move {x} {y}", "wait 0.1", f"button {MOUSE_LEFT} 1", "wait 0.05",
            *(line for step in steps for line in (step, "wait 0.02")), "wait 0.05", f"button {MOUSE_LEFT} 0")


def pointer(kind):
    """NAV-5: a list, a value, a message and the keyboard are used with the mouse or a finger alone."""
    press = click if kind == "mouse" else tap
    lists = LIVE / f"{kind}-playlists"
    lists.mkdir(exist_ok=True)
    write_playlist(lists, "Letters", GAMES)
    with RetroArch(kind, "asan", "minui", playlist_directory=lists, menu_mouse_enable=str(kind == "mouse").lower(),
                   menu_pointer_enable=str(kind == "touch").lower(), menu_show_sublabels="false") as ra:
        def row():
            """The selected row, from 0."""
            raw, path = ra.pixels(0.5)
            found = [n for n in range(8) if pixel(raw, 24, 100 + n * 40) == WHITE]
            check(len(found) == 1, f"{len(found)} rows are selected: {path}")
            return found[0]

        def expect_row(n, when):
            here = row()
            check(here == n, f"row {here} is selected, not {n}, {when}: shot-{ra.shots}.png in {ra.dir}")

        def title():
            return area(ra.pixels(0.5)[0], 0, 0, 640, 80)

        ra.point(*press(100, 100 + 3 * 40))
        expect_row(3, "after pressing row 3")
        main = title()
        if kind == "mouse":
            ra.point("wheel 1")
            expect_row(4, "after the wheel is turned down")
            ra.point("wheel -1", "wait 0.2", "wheel -1")
            expect_row(2, "after it is turned up twice")
        ra.select("MENU_RIGHT")
        settings = title()
        check(settings != main, "the tab did not change")

        # Into a page and out of it.
        ra.point(*press(100, 100 + 2 * 40))
        expect_row(2, "in Settings")
        ra.point(*press(100, 100 + 2 * 40))
        check(title() != settings, "pressing the selected row does not open it")
        ra.point(*(click(300, 300, MOUSE_RIGHT) if kind == "mouse" else tap(100, 50)))
        check(title() == settings, "not back in Settings")
        expect_row(2, "after coming back")

        # A message goes away wherever it is pressed.
        before = ra.pixels(0.5)[0]
        ra.key(KEY_RIGHT_SHIFT)
        check(ra.pixels(0.5)[0] != before, "no message")
        ra.point(*press(300, 200))
        check(ra.pixels(0.5)[0] == before, "the message is still there, or the list was pressed through it")

        # A search in the playlist: b, 1 and OK.
        ra.select("MENU_LEFT")
        ra.select("MENU_LEFT")
        ra.key(KEY_SLASH)
        for x, y in ((264, 357), (44, 189), (594, 245)):
            ra.point(*press(x, y))
            shot = ra.pixels(0.2)[1]
        found = [ra.select("MENU_DOWN") for _ in range(2)]
        check(all("B1 Game" in f for f in found), f"searching for b1 finds {found}: {shot}")
        ra.quit()
    return "list, message and keyboard"


def swipes():
    """NAV-5: swipes change the tab, the page and a value, and a long press puts a value back."""
    lists = LIVE / "swipes-playlists"
    lists.mkdir(exist_ok=True)
    write_playlist(lists, "Letters", GAMES)
    with RetroArch("swipes", "asan", "minui", screen="x11", playlist_directory=lists, menu_show_sublabels="false") as ra:
        def title():
            return area(ra.pixels(0.5)[0], 0, 0, 640, 80)

        main = title()
        ra.point(*swipe(500, 300, 200, 300))
        settings = title()
        check(settings != main, "a swipe to the left does not go to the next tab")
        ra.point(*swipe(200, 300, 500, 300))
        check(title() == main, "a swipe to the right does not go back a tab")

        ra.select("MENU_LEFT")
        ra.point(*swipe(300, 370, 300, 120))
        entry = ra.select("MENU_DOWN")
        check(entry == GAMES[8], f"after a swipe up and down once it is {entry!r}")
        ra.point(*swipe(300, 120, 300, 370))
        entry = ra.select("MENU_DOWN")
        check(entry == GAMES[2], f"after a swipe down and down once it is {entry!r}")

        ra.select("MENU_RIGHT")
        if "Background Color" not in to_appearance(ra):
            ra.find("Background Color")
        raw, _ = ra.pixels(1)
        y = next(y for y in range(100, 400, 40) if pixel(raw, 24, y) == WHITE)
        ra.point(*swipe(200, y, 500, y))
        raw, path = ra.pixels(1)
        check(pixel(raw, 5, 240) != BLACK, f"a swipe does not change the value: {path}")
        ra.point(*click(200, y, held=1.8))
        raw, path = ra.pixels(1)
        check(pixel(raw, 5, 240) == BLACK, f"a long press does not put the value back: {path}")
        ra.quit()
    return "tabs, pages, a value and its default"


# Of src/theme.c: background, panel and text, and the two accents used here.
GRUVBOX = tuple(bytes.fromhex(c) for c in ("282828", "3C3836", "EBDBB2"))
LATTE = tuple(bytes.fromhex(c) for c in ("EFF1F5", "E6E9EF", "4C4F69"))
YELLOW, PINK = bytes.fromhex("FABD2F"), bytes.fromhex("FF7EDB")


def expect_colours(ra, scheme, pill, when):
    """The background, the panels, the buttons and the pill have these colours."""
    background, panel, text = scheme
    raw, path = ra.pixels(1)
    here = {"background": pixel(raw, 5, 240), "title": pixel(raw, 40, 25), "hints": pixel(raw, 610, 430)}
    check(here == {"background": background, "title": panel, "hints": panel}, f"{ {k: v.hex() for k, v in here.items()} } {when}: {path}")
    check(text in {pixel(raw, x, 415) for x in range(380, 600)}, f"the buttons are not {text.hex()} {when}: {path}")
    check(any(pixel(raw, 24, y) == pill for y in range(80, 400)), f"the pill is not {pill.hex()} {when}: {path}")
    return path


def to_appearance(ra):
    ra.select("MENU_RIGHT")
    ra.find("User Interface")
    ra.select("MENU_B")
    ra.find("Appearance")
    return ra.select("MENU_B")


def colours():
    """COL-1: both colours are changed in the menu, seen at once and kept after a restart."""
    def choose(ra, name):
        """Opens the list of a setting and goes down to one, which is seen after OK."""
        ra.select("MENU_B")
        ra.find(name)
        ra.send("MENU_B")

    def setting(ra, name):
        entry = to_appearance(ra) if name == "Background Color" else ""
        return entry if name in entry else ra.find(name)

    with RetroArch("colours", "full", "minui", config_save_on_exit="true") as ra:
        entry = setting(ra, "Background Color")
        check("MinUI Black" in entry, f"the default is {entry!r}")
        choose(ra, "Gruvbox Dark")
        expect_colours(ra, GRUVBOX, GRUVBOX[2], "with only a background chosen")
        entry = ra.find("Accent Color")
        check("Text Color" in entry, f"the default is {entry!r}")
        choose(ra, "Gruvbox Yellow")
        dark = expect_colours(ra, GRUVBOX, YELLOW, "with both chosen")
        last = ra.select("MENU_LEFT")
        check("Gruvbox Orange" in last, f"left gives {last!r}")
        ra.select("MENU_RIGHT")
        ra.quit()
        saved = dict(line.split(" = ", 1) for line in (ra.dir / "retroarch.cfg").read_text().splitlines() if " = " in line)
    saved = {k: v.strip('"') for k, v in saved.items() if k in ("minui_background", "minui_accent")}
    check(saved == {"minui_background": "5", "minui_accent": "7"}, f"saved as {saved}")
    with RetroArch("colours-kept", "small", "minui", **saved) as ra:
        entry = setting(ra, "Background Color")
        check("Gruvbox Dark" in entry, f"after a restart it is {entry!r}")
        expect_colours(ra, GRUVBOX, YELLOW, "after a restart")
        ra.quit()
    # A light one, with an accent that is lost on it as it is; and numbers that are in no table.
    with RetroArch("colours-light", "full", "minui", minui_background=2, minui_accent=15) as ra:
        entry = setting(ra, "Background Color")
        raw, light = ra.pixels(1)
        pill = next(p for p in (pixel(raw, 24, y) for y in range(80, 400)) if p != LATTE[0] and p != LATTE[1])
        check(pill != PINK, f"the pill was not moved: {light}")
        expect_colours(ra, LATTE, pill, "on a light background")
        ra.quit()
    with RetroArch("colours-unknown", "asan", "minui", minui_background=99, minui_accent=99) as ra:
        to_appearance(ra)
        expect_colours(ra, (BLACK, PANEL, WHITE), WHITE, "with numbers that do not exist")
        ra.quit()
    return f"look at {dark.relative_to(ROOT)} {light.relative_to(ROOT)}"


def no_assets():
    """DRV-6: with an empty assets folder the menu, its messages and the keyboard still work, in RetroArch's own font."""
    empty = LIVE / "assets-none"
    empty.mkdir(exist_ok=True)
    with RetroArch("no-assets", "asan", "minui", assets_directory=empty) as ra:
        raw, path = expect_menu(ra, "without assets")
        check(any(pixel(raw, x, y) == BLACK for x in range(36, 100) for y in range(90, 110)), f"no text on the pill: {path}")
        check(ra.select("MENU_RIGHT").startswith("Settings"), "right does nothing")
        ra.key(KEY_RIGHT_SHIFT)
        raw, path = ra.pixels(1)
        check(pixel(raw, 100, 140) == PANEL, f"no message: {path}")
        ra.send("MENU_A")
        ra.key(KEY_SLASH)
        raw, path = ra.pixels(1)
        check(pixel(raw, 24, 189) == WHITE, f"no keyboard: {path}")
        ra.quit()
    return str(path.relative_to(ROOT))


TESTS = {
    "same-entries": same_entries,
    "fullscreen": fullscreen,
    "games": games,
    "navigation": navigation,
    "play": play,
    "fonts": fonts,
    "fonts-small": fonts_small,
    "drivers": drivers,
    "scrolling": scrolling,
    "sizes": sizes,
    "status": status,
    "hints": hints,
    "messages": messages,
    "keyboard": keyboard,
    "mouse": lambda: pointer("mouse"),
    "touch": lambda: pointer("touch"),
    "swipes": swipes,
    "colours": colours,
    "no-assets": no_assets,
    "values": values,
    "measured": measured,
    "tabs-full": lambda: tabs("tabs-full", "full"),
    "tabs-small": lambda: tabs("tabs-small", "small"),
    "over-game-full": lambda: over_game("over-game-full", "full"),
    "over-game-small": lambda: over_game("over-game-small", "small"),
    "over-game-glcore": lambda: over_game("over-game-glcore", "full", "glcore"),
    "over-game-vulkan": lambda: over_game("over-game-vulkan", "full", "vulkan"),
    "over-game-threaded": lambda: over_game("over-game-threaded", "asan", video_threaded="true"),
    "ozone": lambda: same("ozone", 2),
    "rgui": lambda: same("rgui", 7),
}


def main():
    names = sys.argv[1:] or list(TESTS)
    LIVE.mkdir(parents=True, exist_ok=True)
    subprocess.run(["gcc", "-shared", "-fPIC", "-O1", f"-I{BUILD}/retroarch/libretro-common/include",
                    ROOT / "tests/core.c", "-o", CORE], check=True)
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("JOBS", 4))) as pool:
        running = {pool.submit(TESTS[n]): n for n in names}
        for f in concurrent.futures.as_completed(running):
            try:
                print(f"ok    {running[f]}: {f.result()}", flush=True)
            except Exception as e:
                failed = 1
                print(f"FAIL  {running[f]}: {e}", flush=True)
    return failed


if __name__ == "__main__":
    sys.exit(main())
