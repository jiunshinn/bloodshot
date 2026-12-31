"""Drive only the isolated Xvfb display started by tests/desktop.sh."""
import io
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile
import time
from PIL import Image, ImageGrab, ImageChops, ImageDraw, ImageFont

assert os.getenv('BLOODSHOT_TEST_DISPLAY') == os.environ['DISPLAY']
exe = str(Path(sys.argv[1]).resolve())
folder = tempfile.TemporaryDirectory()
root = Path(folder.name)
docs = Path(sys.argv[2]) if len(sys.argv)>2 else root
docs.mkdir(exist_ok=True)

def run(*args):
    return sp.check_output([str(a) for a in args], timeout=8)

def x(*args):
    return run("xdotool", *args).decode().strip()

def window(proc, name="Bloodshot", wait=4):
    end = time.monotonic()+wait
    while time.monotonic()<end:
        assert proc.poll() is None, f"app exited with {proc.returncode}"
        try:
            return x("search","--all","--onlyvisible","--pid",proc.pid,"--name",name).splitlines()[0]
        except (sp.CalledProcessError, IndexError):
            time.sleep(.04)
    raise TimeoutError(f"No window named {name}")

def invisible(proc, title):
    try: return not x("search","--all","--onlyvisible","--pid",proc.pid,"--name",title)
    except sp.CalledProcessError: return True

def geometry(wid):
    props = dict(s.split("=") for s in x("getwindowgeometry","--shell",wid).splitlines())
    return tuple(int(props[k]) for k in ["X","Y","WIDTH","HEIGHT"])

def shot(wid,name):
    time.sleep(.16)
    left,top,w,h = geometry(wid)
    img = ImageGrab.grab(bbox=(left,top,left+w,top+h), xdisplay=os.environ["DISPLAY"])
    img.save(docs/name)
    return img

def click(wid,px,py):
    x("mousemove","--window",wid,px,py,"click","1")
    time.sleep(.05)

def drag(wid,x1,y1,x2,y2):
    x("mousemove","--window",wid,x1,y1,"mousedown","1","sleep",".045","mousemove","--window",wid,x2,y2,"sleep",".06","mouseup","1")
    time.sleep(.07)

def key(*names):
    x("key","--delay","30",*names)
    time.sleep(.09)

def clipboard():
    key("ctrl+c")
    return clipboard_pixels()

def clipboard_pixels():
    data = run("xclip","-selection","clipboard","-t","image/png","-out")
    img = Image.open(io.BytesIO(data))
    img.load()
    return img.convert("RGBA")

def equal(a,b):
    return a.size == b.size and all(high == 0 for _,high in ImageChops.difference(a.convert("RGBA"), b.convert("RGBA")).getextrema())

def capture_tests(wid):
    x("mousemove",0,0)
    original = shot(wid,"source.png")
    assert original.size == (1200,860)
    x0,y0,_,_ = geometry(wid)
    run(exe, "--screen", "-o",root/"full.png")
    with Image.open(root/"full.png") as image:
        assert image.size == (1500,1024)
        assert equal(image.crop((x0,y0,x0+1200,y0+860)), original)
    with sp.Popen([exe,"--area","-o",root/"area.png"]) as grab:
        area = window(grab,"Select")
        time.sleep(.14)
        drag(area,x0+481,y0+261,x0+80,y0+100)
        assert grab.wait(timeout=4) == 0
    with Image.open(root/"area.png") as image:
        assert equal(image,original.crop((80,100,481,261))), image.size
    with sp.Popen([exe,"--window","-o",root/"window.png"]) as grab:
        window(grab,"Select")
        time.sleep(.14)
        x("mousemove",x0+300,y0+200,"click","1")
        assert grab.wait(timeout=4) == 0
    with Image.open(root/"window.png") as image:
        assert equal(image, original), image.size
    with sp.Popen([exe,"--area","-o",root/"cancel.png"]) as grab:
        overlay = window(grab,"Select")
        x("windowfocus",overlay)
        key("Escape")
        assert grab.wait(timeout=4)==2
    assert not (root/"cancel.png").exists()
    with sp.Popen([exe,"--screen","--delay","8","-o",root/"delay.png"]) as grab:
        dialog = window(grab)
        x("windowfocus", dialog)
        key("Escape")
        assert grab.wait(timeout=4)==2
    assert not (root/"delay.png").exists()
    print("PASS   Screen, reverse area, window, cancellation, delay and exact pixels", flush=True)

def editor_tests(proc,wid):
    x("windowfocus",wid)
    assert geometry(wid)[2:] == (1200,860), geometry(wid)
    x("mousemove",1,1)
    run(exe,"--sample","-o", root/"sample.png")
    original = Image.open(root/"sample.png")
    assert equal(clipboard(), original)
    print("PASS   Sample and clipboard",flush=True)
    key("b")
    drag(wid,200,240,290,300)
    covered = clipboard()
    assert covered.getpixel((311,275)) == (18,19,22,255), covered.getpixel((311,275))
    key("x")
    drag(wid,170,204,370,353)
    mosaic = clipboard()
    assert mosaic.getpixel((311,275)) == (18,19,22,255)
    key("ctrl+z")
    assert equal(clipboard(), covered)
    key("ctrl+z")
    assert equal(clipboard(), original)
    key("ctrl+shift+z")
    assert equal(clipboard(), covered)
    key("ctrl+z")
    print("PASS   Opaque cover, overlapping mosaic, undo and redo",flush=True)
    for tool in ["l","p","h","r","o","n","a"]:
        key(tool)
        drag(wid,240,280,460,402)
        assert not equal(clipboard(), original),tool
        key("ctrl+z")
        assert equal(clipboard(),original),tool
    print("PASS   Line, pen, highlight, rectangle, ellipse, step and arrow", flush=True)
    key("c")
    drag(wid,600,473,12,81)
    out = clipboard()
    assert out.size==(900,600),out.size
    assert equal(out,original.crop((0,0,900,600)))
    key("ctrl+z")
    assert equal(clipboard(),original)
    print("PASS   Crop, undo and native image size",flush=True)
    key("ctrl+r")
    key("Down","Down","Down","Return")
    time.sleep(.12)
    x("windowfocus",wid)
    assert clipboard().size == (900,540)
    key("ctrl+r")
    key("Up","Return")
    enter(proc,"Output size","555")
    x("windowfocus",wid)
    assert clipboard().size == (555,333)
    key("ctrl+z","ctrl+z")
    assert equal(clipboard(),original)
    print("PASS   Output widths and return to original pixels",flush=True)
    key("ctrl+v")
    time.sleep(.2)
    panel=window(proc,"Previews")
    click(panel,100,202)
    wid=window(proc,"Draw")
    x("windowfocus",wid)
    key("ctrl+Tab")
    assert equal(clipboard(),original)
    key("y")
    pin = window(proc,"Pinned")
    x("windowfocus",pin)
    key("Escape")
    x("windowfocus",wid)
    print("PASS   Paste, switch, close and pin",flush=True)


def enter(proc, name, text):
    dialog = window(proc,name)
    x("windowfocus",dialog)
    time.sleep(.18)
    key("ctrl+a")
    x("type","--delay","5",text)
    key("Return")
    time.sleep(.25)

def text_and_save(proc, wid):
    original = clipboard()
    key("i")
    click(wid,306,375)
    sampled = run("xclip","-selection","clipboard","-out").decode()
    expect = "#%02X%02X%02X" % original.getpixel((450,450))[:3]
    assert sampled==expect, (sampled,expect)
    key("t")
    click(wid,210,243)
    enter(proc,"Text annotation","Beacon")
    x("windowfocus",wid)
    first = clipboard()
    assert not equal(first,original)
    key("v")
    click(wid,233,243)
    key("Return")
    enter(proc,"Text annotation","Lighthouse")
    x("windowfocus",wid)
    second = clipboard()
    assert not equal(first,second)
    key("ctrl+d","Right","shift+Down")
    assert not equal(clipboard(),second)
    key("Delete")
    assert equal(clipboard(),second)
    key("a")
    drag(wid,287,252,325,334)
    key("n")
    click(wid,190,243)
    x("mousemove",1,1)
    time.sleep(.15)
    annotated = clipboard()
    target = root/"saved-local.png"
    key("ctrl+s")
    enter(proc,"Save image",str(target))
    for _ in range(50):
        if target.exists(): break
        time.sleep(.04)
    assert target.exists(),target
    with Image.open(target) as im:
        assert equal(im,annotated)
    x("windowfocus",wid)
    key("ctrl+w")
    time.sleep(.15)
    assert geometry(window(proc,"Previews"))[2:]==(226,284)
    assert invisible(proc,"Draw")
    print("PASS   Picker, text, edit, duplicate, nudge, delete, save and clean close",flush=True)

def overlay_test():
    # The same final rectangle must look identical after a long drag across all
    # four screen edges. Compare the entire overlay, including outside the box.
    def view(points):
        x("mousemove",1,1)
        proc=sp.Popen([exe,"--area"])
        try:
            overlay=window(proc,"Select")
            x("windowfocus",overlay)
            time.sleep(.13)
            x("mousemove",730,490,"mousedown",1,"sleep",".07")
            for px,py in points+[(405,230)]:
                x("mousemove",px,py,"sleep",".05")
            image = ImageGrab.grab(xdisplay=os.environ["DISPLAY"])
            x("key","Escape","mouseup",1)
            assert proc.wait(timeout=4)==2
            return image
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait(timeout=5)
    direct = view([])
    around = view([(5,28),(1451,958),(432,1014),(1400,30),(728,491),(430,541)])
    assert equal(direct,around), ImageChops.difference(direct,around).getbbox()
    print("PASS   No stale edges, guides or magnifier pixels after reversing a drag", flush=True)

def join_test():
    run(exe,"--sample","-o",root/"pages.png")
    first, second = root/"page-one.png", root/"page-two.png"
    with Image.open(root/"pages.png") as source:
        original = source.convert("RGBA")
    original.crop((0,0,800,520)).save(first)
    original.crop((0,412,800,1080)).save(second)
    proc = sp.Popen([exe,first,"--edit","--redact","10,22,29,42"])
    try:
        wid=window(proc,"page-one")
        x("windowfocus",wid)
        time.sleep(.2)
        key("ctrl+j")
        enter(proc,"Open image",str(second))
        key("Down","Return")
        panel=window(proc,"Previews")
        click(panel,100,geometry(panel)[3]-85)
        x("windowfocus",window(proc,"Joined image"))
        out=clipboard()
        expected = original.crop((0,0,800,1080))
        expected.paste((18,19,22,255),(10,22,39,64))
        assert equal(out,expected),out.size
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=5)
    print("PASS   Editor joins pages with exact pixels and preserves privacy covers",flush=True)

def privacy_tests():
    # Only the covered source pixels differ. They must have zero influence on
    # the preview, adjacent pixel blocks or the color picker.
    outputs = []
    for value in (0,255):
        source = root / f"hidden-{value}.png"
        page = Image.new("RGB",(800,480),(51,94,112))
        page.paste((value,0,0),(124,114,151,149))
        page.paste((value,0,0),(0,0,11,14))
        page.save(source)
        proc = sp.Popen([exe,source,"--edit","--redact","124,114,27,35","--redact","0,0,11,14"])
        try:
            wid = window(proc,"Draw")
            x("windowfocus",wid)
            time.sleep(.25)
            key("i")
            click(wid,144,185)
            assert run("xclip","-selection","clipboard","-out").decode()=="#121316"
            key("x")
            drag(wid,107,139,315,345)
            result=clipboard()
            assert result.size == (800,480) and result.getpixel((130,125)) == (18,19,22,255)
            key("ctrl+w")
            panel = window(proc,"Previews")
            x("mousemove",1,1)
            outputs.append((result,shot(panel,f"covered-{value}.png")))
        finally:
            if proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=5)
    for a,b in zip(*outputs): assert equal(a,b)
    print("PASS   Hidden pixels cannot affect the picker, nearby mosaic blocks or preview pixels",flush=True)

def tray_test():
    manager = sp.Popen(["stalonetray","--geometry","1x1+30+30","--icon-size","32","--slot-size","40","--config","/dev/null"],stderr=sp.DEVNULL)
    try:
        time.sleep(.3)
        proc = sp.Popen([exe,"--tray","--copy"])
        try:
            # The tray owns the icon's XEmbed container. It may omit _NET_WM_PID.
            time.sleep(.45)
            assert proc.poll() is None
            x("mousemove",50,50,"click","1")
            overlay=window(proc,"Select")
            time.sleep(.15)
            drag(overlay,220,170,451,332)
            panel=window(proc,"Previews")
            time.sleep(.25)
            data=run("xclip","-selection","clipboard","-t","image/png","-out")
            with Image.open(io.BytesIO(data)) as image:
                assert image.size==(231,162)
            click(panel,208,18)
            time.sleep(.4)
            assert proc.poll() is None
            x("mousemove",50,50,"click","1")
            overlay=window(proc,"Select")
            x("windowfocus",overlay)
            key("Escape")
            assert proc.poll() is None
            time.sleep(.4)
            x("mousemove",50,50,"click","1")
            overlay=window(proc,"Select")
            drag(overlay,150,110,272,254)
            panel=window(proc,"Previews")
            click(panel,100,50)
            x("windowfocus",window(proc,"Draw"))
            key("ctrl+q")
            assert proc.wait(timeout=4)==0
        finally:
            if proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=5)
    finally:
        manager.terminate()
        manager.wait(timeout=4)
    print("PASS   Tray capture, automatic copy, hide, cancel, capture again and quit",flush=True)

def text_recognition():
    source = root/"letters.png"
    page = Image.new("RGB",(840,230),"white")
    ink = ImageDraw.Draw(page)
    font = ImageFont.truetype("assets/InterVariable.ttf",66)
    ink.text((35,28),"LOCAL CAPTURE",font=font,fill="black")
    ink.text((35,112),"Screen 203",font=font,fill="black")
    page.save(source)
    test = sp.Popen([exe,"--ocr",source])
    try:
        prompt = window(test,"Recognized text",7)
        x("windowfocus",prompt)
        time.sleep(.1)
        key("ctrl+a","ctrl+c")
        text = run("xclip","-selection","clipboard","-out").decode()
        assert "LOCAL CAPTURE" in text, text
        key("Escape")
        click(window(test,"Previews"),208,18)
        assert test.wait(timeout=5)==0
    finally:
        if test.poll() is None:
            test.terminate()
            test.wait(timeout=5)
    print("PASS   Local Tesseract OCR and text clipboard",flush=True)

if __name__=="__main__":
    app = sp.Popen([exe,"--sample","--edit"])
    try:
        win = window(app,"Draw")
        capture_tests(win)
        editor_tests(app,win)
        text_and_save(app,win)
        click(window(app,"Previews"),208,18)
        click(window(app,"Previews"),208,18)
        assert app.wait(timeout=5) == 0
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(timeout=5)
    overlay_test()
    privacy_tests()
    join_test()
    if os.getenv("BLOODSHOT_TEST_OCR")=="1":
        text_recognition()
    if os.getenv("BLOODSHOT_TEST_TRAY")=="1":
        tray_test()
