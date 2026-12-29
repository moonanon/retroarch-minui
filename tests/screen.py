#!/usr/bin/python3
"""Runs a program on a virtual screen and records what is on it: screen.py <folder> <display name> <width>x<height> wayland|x11 <program> [arguments]

Used by live.py, inside its own D-Bus session. The latest pictures are kept in <folder>/screen-*.rgb, as RGB.
Lines written to <folder>/keys are carried out on the virtual keyboard, mouse and touchscreen:
    <code>                  presses a key (linux/input-event-codes.h)
    move <x> <y>            puts the mouse there
    button <code> <1|0>     presses a mouse button, or lets go of it
    wheel <1|-1>            turns the wheel down or up by a notch
    touch <x> <y>           puts a finger there
    drag <x> <y>            moves the finger there
    lift                    takes it off again
    wait <seconds>
Needs mutter, python3-dbus, python3-gobject and GStreamer's PipeWire source, all part of a GNOME desktop.
"""
import os, subprocess, sys, time

import dbus
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

folder, display, size, kind, *program = sys.argv[1:]
width, height = size.split("x")
if kind == "x11":
    # Unset would mean wayland-0, the real desktop, so name one that does not exist.
    program = ["env", "WAYLAND_DISPLAY=minui-none", *program]
DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
loop = GLib.MainLoop()
mutter = subprocess.Popen(["mutter", "--headless", *(["--no-x11"] if kind == "wayland" else []), "--virtual-monitor", f"{size}@60",
                           "--wayland-display", display, "--", *program])
children = []
awake = set()


def record(node):
    children.append(subprocess.Popen(
        ["gst-launch-1.0", "-q", "pipewiresrc", f"path={node}", "!", "videoconvert", "!",
         f"video/x-raw,format=RGB,width={width},height={height}", "!",
         "multifilesink", f"location={folder}/screen-%06d.rgb", "max-files=4"]))


for _ in range(100):
    if all(bus.name_has_owner(f"org.gnome.Mutter.{name}") for name in ("ScreenCast", "RemoteDesktop")):
        break
    time.sleep(0.05)
cast = dbus.Interface(bus.get_object("org.gnome.Mutter.ScreenCast", "/org/gnome/Mutter/ScreenCast"),
                      "org.gnome.Mutter.ScreenCast")
desktop = dbus.Interface(bus.get_object("org.gnome.Mutter.RemoteDesktop", "/org/gnome/Mutter/RemoteDesktop"),
                         "org.gnome.Mutter.RemoteDesktop")
remote_object = bus.get_object("org.gnome.Mutter.RemoteDesktop", desktop.CreateSession())
remote = dbus.Interface(remote_object, "org.gnome.Mutter.RemoteDesktop.Session")
session_id = remote_object.Get("org.gnome.Mutter.RemoteDesktop.Session", "SessionId", dbus_interface="org.freedesktop.DBus.Properties")
# Mouse and finger positions are positions in this stream, so the two sessions belong together. Starting one starts both.
session = dbus.Interface(bus.get_object("org.gnome.Mutter.ScreenCast", cast.CreateSession({"remote-desktop-session-id": session_id})),
                         "org.gnome.Mutter.ScreenCast.Session")
stream = bus.get_object("org.gnome.Mutter.ScreenCast",
                        session.RecordMonitor("Meta-0", dbus.Dictionary({"cursor-mode": dbus.UInt32(0)}, signature="sv")))
stream.connect_to_signal("PipeWireStreamAdded", record, dbus_interface="org.gnome.Mutter.ScreenCast.Stream")
remote.Start()


def press(code):
    remote.NotifyKeyboardKeycode(dbus.UInt32(code), True)
    time.sleep(0.12)
    remote.NotifyKeyboardKeycode(dbus.UInt32(code), False)


def wake(what):
    """The first key, movement or touch only makes the device appear, so it is one that does nothing: F13, or the bottom left corner."""
    device = {"move": "mouse", "button": "mouse", "wheel": "mouse", "touch": "touch"}.get(what, "keyboard")
    if what in ("wait", "drag", "lift") or device in awake:
        return
    awake.add(device)
    corner = dbus.Double(1), dbus.Double(int(height) - 2)
    if device == "mouse":
        remote.NotifyPointerMotionAbsolute(stream.object_path, *corner)
    elif device == "touch":
        remote.NotifyTouchDown(stream.object_path, dbus.UInt32(0), *corner)
        time.sleep(0.1)
        remote.NotifyTouchUp(dbus.UInt32(0))
    else:
        press(183)
    time.sleep(0.5)


def carry_out(line):
    what, *numbers = line.split()
    wake(what)
    if what == "move":
        remote.NotifyPointerMotionAbsolute(stream.object_path, *map(float, numbers))
    elif what == "button":
        remote.NotifyPointerButton(dbus.Int32(int(numbers[0])), numbers[1] == "1")
    elif what == "wheel":
        remote.NotifyPointerAxisDiscrete(dbus.UInt32(0), dbus.Int32(int(numbers[0])))
    elif what == "touch":
        remote.NotifyTouchDown(stream.object_path, dbus.UInt32(0), *map(float, numbers))
    elif what == "drag":
        remote.NotifyTouchMotion(stream.object_path, dbus.UInt32(0), *map(float, numbers))
    elif what == "lift":
        remote.NotifyTouchUp(dbus.UInt32(0))
    elif what == "wait":
        time.sleep(float(numbers[0]))
    else:
        press(int(what))


def watch():
    if mutter.poll() is None:
        try:
            with open(f"{folder}/keys") as f:
                lines = f.read().splitlines()
            os.remove(f"{folder}/keys")
        except OSError:
            lines = []
        for line in lines:
            carry_out(line)
        return True
    loop.quit()
    return False


GLib.timeout_add(100, watch)
loop.run()
for child in children:
    child.terminate()
sys.exit(mutter.returncode)
