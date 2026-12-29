/* Presses buttons of a PaperPlane handheld's own gamepad, as if by hand: device-press <button>[:<ms held>] ...
 * Buttons are b a y x l r l2 r2 select start menu l3 r3 up down left right. "wait:<ms>" waits; "menu+x" holds one while pressing the other. */
#include <fcntl.h>
#include <linux/input.h>
#include <linux/joystick.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static const char *const names[] = { "b", "a", "y", "x", "l", "r", "l2", "r2", "select", "start", "menu", "l3", "r3", "up", "down", "left", "right" };
static __u16 codes[KEY_MAX - BTN_MISC + 1];
static int pad;

static void set(int button, int down)
{
	struct input_event e[2] = { { .type = EV_KEY, .code = codes[button], .value = down }, { .type = EV_SYN } };
	if (write(pad, e, sizeof e) != sizeof e) perror("write");
}

static int find(const char *name)
{
	for (int i = 0; i < (int)(sizeof names / sizeof *names); i++)
		if (!strcmp(name, names[i])) return i;
	fprintf(stderr, "no button %s\n", name);
	exit(1);
}

int main(int argc, char **argv)
{
	int js = open("/dev/input/js0", O_RDONLY | O_NONBLOCK);
	char path[32], name[64] = "";
	if (js < 0 || ioctl(js, JSIOCGBTNMAP, codes) < 0) return perror("js0"), 1;
	for (int i = 0; i < 16; i++) {
		snprintf(path, sizeof path, "/dev/input/event%d", i);
		pad = open(path, O_RDWR);
		if (pad >= 0 && ioctl(pad, EVIOCGNAME(sizeof name), name) > 0 && strstr(name, "Gamepad")) break;
		if (pad >= 0) close(pad);
		pad = -1;
	}
	if (pad < 0) return fputs("no gamepad\n", stderr), 1;
	for (int i = 1; i < argc; i++) {
		char *time = strchr(argv[i], ':'), *plus = strchr(argv[i], '+');
		int ms = time ? atoi(time + 1) : 80, held = -1;
		if (time) *time = 0;
		if (!strcmp(argv[i], "wait")) { usleep(ms * 1000); continue; }
		if (plus) { *plus = 0; held = find(argv[i]); set(held, 1); usleep(80000); }
		int button = find(plus ? plus + 1 : argv[i]);
		set(button, 1);
		usleep(ms * 1000);
		set(button, 0);
		if (held >= 0) { usleep(50000); set(held, 0); }
		usleep(250000);
	}
	return 0;
}
