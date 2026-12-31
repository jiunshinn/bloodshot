"""Check that screen coordinates and files remain in physical pixels at each desktop scale."""
import os
import subprocess as sp
import time

from PIL import Image
from desktop import exe, root, run, x, key, window, geometry, drag, equal, shot, clipboard

display = tuple(map(int, x("getdisplaygeometry").split()))
for scale in {(1024,768):(2.0,), (1366,768):(1.25,)}.get(display,(1.25,1.5,2.0)):
    os.environ["QT_SCALE_FACTOR"] = str(scale)
    app=sp.Popen([exe,"--sample","--edit"])
    try:
        win = window(app,"Draw")
        x("mousemove",0,0)
        original=shot(win,f"source-{scale}.png")
        x0,y0,w,h = geometry(win)
        assert min(620*scale,display[0]-32*scale)-1 <= w <= 1200*scale and min(320*scale,display[1]-72*scale)-1 <= h <= 860*scale, (w,h)
        screen = root/f"screen-{scale}.png"
        run(exe,"--screen","-o",screen)
        with Image.open(screen) as img:
            assert img.size == display
            assert equal(img.crop((x0,y0,x0+w,y0+h)),original)
        for mode in ("area","window"):
            path = root/f"{mode}-{scale}.png"
            request = sp.Popen([exe,f"--{mode}","-o",path])
            try:
                overlay=window(request,"Select")
                time.sleep(.2)
                if mode=="area":
                    drag(overlay,x0+620,y0+320,x0+115,y0+110)
                    expected=original.crop((115,110,620,320))
                else:
                    x("mousemove",x0+215,y0+152,"click","1")
                    expected=original
                assert request.wait(timeout=6) == 0
            finally:
                if request.poll() is None:
                    request.kill()
                    request.wait()
            with Image.open(path) as img:
                assert equal(img,expected), (mode,img.size,expected.size)
        x("windowfocus",win)
        assert clipboard().size==(1800,1080)
        key("Escape")
        panel = window(app,"Previews")
        time.sleep(.15)
        a,b,pw,ph=geometry(panel)
        assert abs(pw-226*scale)<=1 and abs(ph-137*scale)<=1,(pw,ph)
        assert abs(display[0]-a-pw-18*scale)<=2 and abs(display[1]-b-ph-18*scale)<=2,(a,b,pw,ph)
        x("mousemove",a+int(pw*.45),b+int(ph*.4),"click","1")
        win = window(app,"Draw")
        x("windowfocus",win)
        assert clipboard().size==(1800,1080)
        key("ctrl+q")
        assert app.wait(timeout=4)==0
        print(f"PASS   {display[0]} × {display[1]} at {scale*100:.0f}% display scale, screen, area, window, corner and clipboard",flush=True)
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(timeout=5)
