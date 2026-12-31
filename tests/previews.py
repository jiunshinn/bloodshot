"""Test a real capture, four screen corners, and optional drawing in Xvfb."""
import os
import subprocess as sp
import time
from contextlib import contextmanager
from PIL import Image, ImageGrab
from desktop import (root, exe, run, x, key, click, drag, window, invisible, geometry,
                     equal, clipboard, clipboard_pixels, enter)

assert os.environ["BLOODSHOT_TEST_DISPLAY"] == os.environ["DISPLAY"]
assert x("getdisplaygeometry") == "1500 1024"

@contextmanager
def launch(*args):
    p = sp.Popen([exe,*args])
    try: yield p
    finally:
        if p.poll() is None:
            p.terminate()
            p.wait(timeout=4)

def wait_for(check):
    for _ in range(120):
        if check(): return
        time.sleep(.025)
    raise AssertionError("Timed out waiting for a desktop change")

def panel(p, corner="bottom-right", height=None):
    wid = window(p,"Previews")
    def placed():
        a,b,w,h = geometry(wid)
        return (w == 226 and a == (18 if corner.endswith("left") else 1256)
                and b == (18 if corner.startswith("top") else 1006-h)
                and (height is None or h == height))
    wait_for(placed)
    assert invisible(p,"Draw")
    return wid

def dismiss(wid, y=18):
    click(wid,208,y)

def copy_at(wid, y):
    click(wid,95,y)
    return clipboard_pixels()

def desktop():
    return ImageGrab.grab(xdisplay=os.environ["DISPLAY"])

def move(wid,x1,y1,x2,y2):
    x("mousemove","--window",wid,x1,y1,"mousedown",1,"sleep",".05",
      "mousemove",x2,y2,"sleep",".1","mouseup",1)
    time.sleep(.1)

def test_capture(scene):
    with launch() as app:
        selector=window(app,"Select")
        assert invisible(app,"Draw") and invisible(app,"Previews")
        drag(selector,245,275,930,689)
        stack=panel(app,height=138)
        assert x("getwindowfocus")==scene
        expected=source.crop((245,275,930,689))
        assert equal(copy_at(stack,112),expected)
        assert x("getwindowfocus")==scene and invisible(app,"Draw")
        print("PASS   Launch to area, exact capture and Copy without a change of focus",flush=True)
        dest=root/"raw-area.png"
        click(stack,130,112)
        enter(app,"Save image",str(dest))
        wait_for(dest.exists)
        with Image.open(dest) as img: assert equal(img,expected)
        assert invisible(app,"Draw")
        # The next capture must not contain an old preview or a floating action bar.
        x("windowfocus",scene,"mousemove",600,50)
        run(exe,"--screen")
        stack=panel(app,height=304)
        assert equal(copy_at(stack,282),source)
        assert x("getwindowfocus")==scene
        run(exe,"--screen","-o",root/"batch.png")
        with Image.open(root/"batch.png") as img: assert equal(img,source)
        stack=panel(app,height=304)
        assert equal(copy_at(stack,112),expected)
        print("PASS   Direct Save, repeated shortcut, clean full-screen and batch capture",flush=True)
        # A capture started from the preview is also cancelable.
        click(stack,166,112)
        window(app,"Select")
        assert invisible(app,"Previews")
        key("Escape")
        stack=panel(app,height=304)
        assert equal(copy_at(stack,112),expected)
        dismiss(stack,166)
        stack=panel(app,height=138)
        assert equal(copy_at(stack,112),expected)
        print("PASS   Cancel restores the stack. Dismiss removes only the chosen image.",flush=True)
        click(stack,100,54)
        drawing=window(app,"Draw")
        assert invisible(app,"Previews")
        x("windowfocus",drawing)
        assert equal(clipboard(),expected)
        drag(drawing,110,113,415,315)
        changed=clipboard()
        assert changed.size==expected.size and not equal(changed,expected)
        assert changed.getpixel((98,49))[:3]==(255,89,78)
        x("mousemove",25,25)
        run(exe,"--screen","-o",root/"while-drawing.png")
        with Image.open(root/"while-drawing.png") as img: assert equal(img,source)
        drawing=window(app,"Draw")
        x("windowfocus",drawing)
        assert equal(clipboard(),changed)
        click(drawing,geometry(drawing)[2]-44,25)
        stack=panel(app,height=138)
        assert equal(copy_at(stack,112),changed)
        dismiss(stack)
        prompt=window(app,"^Bloodshot$")
        x("windowfocus",prompt)
        key("Escape")
        click(panel(app),80,60)
        x("windowfocus",window(app,"Draw"))
        key("ctrl+z")
        assert equal(clipboard(),expected)
        key("Escape")
        stack=panel(app)
        assert equal(copy_at(stack,112),expected)
        dismiss(stack)
        assert app.wait(timeout=4)==0
        print("PASS   Pen by default, Done, protect unsaved work, reopen, undo and dismiss",flush=True)

def test_import():
    with launch(root/"raw-area.png","--corner","bottom-right") as app:
        stack=panel(app,height=138)
        run(exe,"--screen")
        stack=panel(app,height=304)
        with Image.open(root/"raw-area.png") as img: assert equal(copy_at(stack,112),img)
        assert equal(copy_at(stack,282),source)
        dismiss(stack,166)
        dismiss(stack)
        assert app.wait(timeout=4)==0
    print("PASS   Repeated capture joins the stack started from a local file",flush=True)

def test_corners():
    with launch("--sample") as app:
        stack=panel(app,height=137)
        for corner,point in zip(("top-left","top-right","bottom-right","bottom-left"),
                                 [(41,55),(1420,40),(1460,960),(125,910)]):
            move(stack,100,42,*point)
            stack=panel(app,corner,137)
        dismiss(stack)
        assert app.wait(timeout=4)==0
    with launch("--sample") as app:
        stack=panel(app,"bottom-left",137)
        run(exe,"--sample","--corner","top-left")
        stack=panel(app,"top-left",284)
        run(exe,"--sample","--corner","top-right")
        stack=panel(app,"top-right",431)
        run(exe,"--sample","--corner","bottom-right")
        stack=panel(app,"bottom-right",463)
        x("mousemove","--window",stack,125,130,"click",4)
        time.sleep(.1)
        click(stack,176,11)
        dismiss(stack,50)
        stack=panel(app,"bottom-right",431)
        for h in (284,137):
            dismiss(stack)
            stack=panel(app,"bottom-right",h)
        dismiss(stack)
        assert app.wait(timeout=4)==0
    print("PASS   Drag to all four corners, remember the choice, switch corners and page through previews",flush=True)

def test_retention(scene):
    # Three different desktop states exercise both paths of the X11 image cache.
    x("mousemove",1,1)
    with launch("--screen","--corner","top-left") as app:
        stack=panel(app,"top-left",156)
        x("windowmove",scene,30,25,"mousemove",1,1)
        time.sleep(.13)
        run(exe,"--screen","-o",root/"moved.png")
        with Image.open(root/"moved.png") as img: moved=img.convert("RGB")
        assert not equal(moved,source)
        run(exe,"--screen")
        stack=panel(app,"top-left",322)
        assert equal(copy_at(stack,132),moved)
        assert equal(copy_at(stack,298),source)
        # Leave one capture on the clipboard and dismiss the other.
        dismiss(stack)
        stack=panel(app,"top-left",156)
        x("windowmove",scene,220,10,"mousemove",1,1)
        time.sleep(.12)
        run(exe,"--screen")
        stack=panel(app,"top-left",322)
        assert equal(clipboard_pixels(),source)
        third=copy_at(stack,132)
        assert not equal(third,source) and not equal(third,moved)
        assert equal(copy_at(stack,298),source)
        dismiss(stack)
        dismiss(stack)
        assert app.wait(timeout=4)==0
    x("windowmove",scene,150,82,"mousemove",1,1)
    time.sleep(.15)
    print("PASS   New captures cannot overwrite earlier previews or clipboard pixels",flush=True)

def test_capacity():
    with launch("--screen","--corner","top-left") as app:
        stack=panel(app,"top-left",156)
        for i in range(7): run(exe,"--sample")
        stack=panel(app,"top-left",463)
        run(exe,"--area")
        time.sleep(.15)
        assert invisible(app,"Select")
        click(stack,55,451)
        click(stack,55,451)
        stack=panel(app,"top-left",482)
        assert equal(copy_at(stack,430),source)
        # Restoring space makes capture available again.
        dismiss(stack,315)
        run(exe)
        window(app,"Select")
        key("Escape")
        panel(app,"top-left")
    print("PASS   A full stack keeps the oldest capture. Dismiss makes space.",flush=True)

def test_picker(scene):
    x("windowfocus",scene,"mousemove",640,490)
    with launch("--corner","bottom-right") as app:
        window(app,"Select")
        key("space")
        x("mousemove",658,494,"click",1)
        stack=panel(app)
        a,b,w,h=geometry(scene)
        assert equal(copy_at(stack,geometry(stack)[3]-22),source.crop((a,b,a+w,b+h)))
        run(exe)
        window(app,"Select")
        key("3")
        stack=panel(app)
        wait_for(lambda: geometry(stack)[3]>200)
        assert equal(copy_at(stack,geometry(stack)[3]-22),source)
        dismiss(stack)
        dismiss(stack)
        assert app.wait(timeout=4)==0
    print("PASS   Space selects a window. The 3 key captures the screen.",flush=True)

with launch("--sample","--edit") as background:
    scene = window(background,"Draw")
    x("windowfocus",scene,"mousemove",25,25)
    time.sleep(.35)
    source=desktop()
    test_capture(scene)
    test_import()
    test_picker(scene)
    test_retention(scene)
    test_capacity()
    test_corners()
