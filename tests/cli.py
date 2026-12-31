"""Local file and export tests. No real screen, clipboard, portal or user files."""
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile
from PIL import Image, ImageChops, PngImagePlugin

exe = Path(sys.argv[1] if len(sys.argv)>1 else "build/bloodshot").resolve()
env = dict(os.environ, QT_QPA_PLATFORM="offscreen", DBUS_SESSION_BUS_ADDRESS="unix:path=/dev/null")
for key in ("DISPLAY","WAYLAND_DISPLAY","WAYLAND_SOCKET"):
    env.pop(key,None)
tmp = tempfile.TemporaryDirectory()
root = Path(tmp.name)
env.update(XDG_RUNTIME_DIR=str(root),XDG_CONFIG_HOME=str(root),XDG_CACHE_HOME=str(root))

def call(*args, success=True):
    p = sp.run([exe,*args],cwd=root,env=env,capture_output=True,timeout=12)
    if success:
        assert p.returncode==0, (args,p.returncode,p.stderr)
    else:
        assert p.returncode in (1,2), (args,p.returncode,p.stderr)
    return p.stdout

def read(path):
    with Image.open(root/path) as im:
        im.verify()
    with Image.open(root/path) as im:
        return im.convert("RGBA")

def same(a,b):
    assert a.size==b.size,(a.size,b.size)
    assert all(peak==0 for _,peak in ImageChops.difference(a,b.convert("RGBA")).getextrema())

assert b"--redact" in call("--help")
assert call("--version").strip()==b"0.2.0"
call("--sample","-o","source.png")
source=read("source.png")
assert source.size==(1800,1080)
call("source.png","--crop","10,20,135,120","--redact","17,22,40,21",
     "--redact","98,118,58,43","-o","한글 and spaces.PNG")
expected=source.crop((10,20,145,140))
expected.paste((18,19,22,255),(7,2,47,23))
expected.paste((18,19,22,255),(88,98,135,120))
same(read("한글 and spaces.PNG"),expected)
print("PASS   CLI, Unicode paths, crop, clipped covers, exact pixel boundaries")

# Three overlapping pages. A disagreement in an unsampled column must keep both images.
top=source.crop((0,0,800,540))
middle=source.crop((0,360,800,800))
bottom=source.crop((0,706,800,1080))
for part, name in ((top,"top.png"),(middle,"mid.png"),(bottom,"bottom.png")):
    part.save(root/name)
call("top.png","--append","mid.png","--append","bottom.png","-o","joined.png")
same(read("joined.png"),source.crop((0,0,800,1080)))
call("top.png","--append","mid.png","--overlap","0","-o","stack.png")
assert read("stack.png").size == (800,980)
middle.putpixel((7,24),(7,17,137,255))
middle.save(root/"partial.png")
call("top.png","--append","partial.png","-o","different.png")
assert read("different.png").size == (800,980)
call("top.png","--append","partial.png","--overlap","180","-o","manual.png")
same(read("manual.png"),source.crop((0,0,800,800)))
print("PASS   Three-page stitch, single-pixel disagreement, full stack and manual overlap")

# Include partial alpha and PNG text. Metadata must never reach a flattened export.
fixture = Image.new("RGBA",(257,197),(255,255,255,255))
fixture.paste((15,67,149,72),(33,61,201,141))
fixture.putpixel((201,142),(240,3,10,255))
info=PngImagePlugin.PngInfo()
info.add_text("Comment","private original comment")
fixture.save(root/"border.png",pnginfo=info)
call("border.png","-o","plain.png")
same(read("plain.png"),fixture)
call("border.png","--trim","-o","trim.png")
same(read("trim.png"),fixture.crop((33,61,202,143)))
for image in ("plain.png","trim.png"):
    assert b"private original" not in (root/image).read_bytes()
mono=Image.new("P",(710,340),0)
mono.putpalette([255,255,255,2,3,4]+[0]*762)
mono.putpixel((175,312),1)
mono.save(root/"palette.png")
call("palette.png","--trim","-o","dot.png")
same(read("dot.png"),mono.crop((175,312,176,313)))
print("PASS   Partial transparency, metadata removal, indexed PNG and 1 px trim")

call("source.png","--crop","0,0,250,159","--redact","60,60,1,1","-o","actual.png")
expected=source.crop((0,0,250,159))
expected.putpixel((60,60),(18,19,22,255))
same(read("actual.png"),expected)
call("source.png","--width","1000","-o","down.png")
assert read("down.png").size == (1000,600)
call("source.png","--width","512","--crop","1,2,160,32","-o","up.png")
assert read("up.png").size == (512,102)
for fmt in ("jpg","webp"):
    out = "encoded."+fmt
    call("source.png","-o",out)
    assert read(out).size==source.size
print("PASS   Unchanged edges, 1 px cover, JPEG and WebP")

saved = (root/"source.png").read_bytes()
(root/"bad.png").write_bytes(b"not an image")
for args in [
    ["--paste","--sample"], ["--window","--area"],["--sample","--delay","3"],["--screen","-d","31"],
    ["--sample","-o","source.png"],["--sample","--redact","20,20,0,5","-o","skip.png"],
    ["--sample","--crop","12,1,9999,4","-o","skip.png"],["--sample","-o","skip.gif"],
    ["--sample","--corner","typo"],["--tray","--edit"],["--sample","--edit","-o","skip.png"],["bad.png","-o","skip.png"],
    ["--sample","--copy","-o","skip.png"],["missing.jpg","-o","skip.png"],
    ["--sample","-o","no_such_folder/skip.png"],
    ["--sample","--width","0","-o","skip.png"],
    ["--tray","--append","mid.png"],
    ["top.png","--append","source.png","-o","skip.png"],
    ["top.png","--append","mid.png","--overlap","440","-o","skip.png"],
    ["top.png","--overlap","0","-o","skip.png"],
    ["--sample","--width","30000","-o","skip.png"],
]:
    call(*args,success=False)
assert saved==(root/"source.png").read_bytes()
assert not list(root.glob("skip.*")) and not list(root.glob(".bloodshot-*"))
print("PASS   No overwrite, invalid commands, corrupt input and temporary file cleanup")
