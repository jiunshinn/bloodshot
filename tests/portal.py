"""Run via wayland.sh. Use real Qt Wayland and a deterministic local portal."""
import os
from pathlib import Path
import subprocess as sp
import sys
import time

from PIL import Image
from gi.repository import GLib
import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop

BASE = "org.freedesktop.portal."
SERVICE = BASE + "Desktop"
INTERFACE = BASE + "Screenshot"
PATH = "/org/freedesktop/portal/desktop"
root = Path(os.environ["XDG_RUNTIME_DIR"])
if not (root / "test.conf").exists() or os.environ["WAYLAND_DISPLAY"] != "bloodshot-test":
    raise RuntimeError("Launch the isolated compositor with tests/wayland.sh")
DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
name = dbus.service.BusName(SERVICE, bus, do_not_queue=True)
exe = Path(sys.argv[1]).resolve()
source = root / "private capture 한글.png"
Image.new("RGB",(211,147),(90,77,60)).save(source)


class Portal(dbus.service.Object):
    calls = []
    targets = 7
    status = 0
    uri = source.as_uri()
    alternate = False

    @dbus.service.method(dbus.INTROSPECTABLE_IFACE, in_signature='', out_signature='s')
    def Introspect(self):
        prop = '<property name="AvailableTargets" type="u" access="read"/>' if self.targets else ''
        return f"""<node><interface name="{INTERFACE}">{prop}
            <method name="Screenshot">
            <arg direction="in" type="s"/><arg direction="in" type="a{{sv}}"/>
            <arg direction="out" type="o"/></method></interface></node>"""

    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="ss", out_signature="v")
    def Get(self, interface, prop):
        assert (interface,prop)==(INTERFACE,"AvailableTargets")
        return dbus.UInt32(self.targets)

    @dbus.service.method(INTERFACE, in_signature="sa{sv}", out_signature="o", sender_keyword="sender")
    def Screenshot(self, parent, options, sender):
        token = options["handle_token"]
        assert token.startswith("bloodshot_")
        self.calls.append((bool(options["interactive"]),int(options.get("target",0))))
        client = sender[1:].replace(".","_")
        handle = f"{PATH}/request/{client}/{token}"
        if self.alternate:
            handle += "_alt"
        def respond():
            msg = dbus.lowlevel.SignalMessage(handle, BASE+"Request","Response")
            msg.set_destination(sender)
            msg.append(self.status, {"uri": self.uri}, signature="ua{sv}")
            bus.send_message(msg)
            return False
        if self.alternate:
            GLib.timeout_add(70,respond)
        else:
            # Fast portals can respond before the D-Bus method returns.
            respond()
        return handle


portal = Portal(name,PATH)
context = GLib.MainContext.default()
def check(mode, target, result=0):
    out = root / f"out-{len(portal.calls)}.png"
    before = len(portal.calls)
    proc = sp.Popen([exe,mode,"-o",out], stderr=sp.PIPE, text=True)
    limit = time.monotonic()+6
    try:
        while proc.poll() is None and time.monotonic()<limit:
            while context.pending():
                context.iteration(False)
            time.sleep(.003)
        assert proc.poll() is not None, (mode, "portal timeout",portal.calls)
        log = proc.stderr.read()
        assert proc.returncode == result, (mode, log, proc.returncode)
        assert portal.calls[before:] == [(mode!="--screen", target)], portal.calls
        assert out.exists() == (result==0)
        assert source.exists()
        if result==0:
            with Image.open(out) as image:
                assert image.size==(211,147) and image.convert("RGB").getpixel((1,1))==(90,77,60)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()


check("--area",4)
check("--window",2)
check("--screen",1)
portal.targets = 1
check("--area",0)
portal.targets = 0
portal.alternate = True
check("--window",0)
portal.alternate = False
portal.status = 1
check("--area",0,2)
portal.status = 2
check("--screen",0,1)
portal.status = 0
portal.uri = "https://example.invalid/private.png"
check("--screen",0,1)
portal.uri = "file://other-host/share/capture.png"
check("--screen",0,1)
print("PASS   Wayland with a test portal, target negotiation, cancel, denial and local-only files")
