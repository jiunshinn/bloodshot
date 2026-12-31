"""Release-build benchmark. Run with tests/benchmark.sh in a virtual X11 session."""
import os
from pathlib import Path
import subprocess as sp
import sys
import time
import tempfile
from statistics import median, quantiles

if os.environ.get("BLOODSHOT_TEST_DISPLAY") != os.environ.get("DISPLAY"):
    raise RuntimeError("Use tests/benchmark.sh to start an isolated display")
exe = str(Path(sys.argv[1]).resolve())
assert sp.check_output(["xdotool","getdisplaygeometry"],text=True).strip()=="3840 2160"
def x(*args):
    return sp.check_output(["xdotool",*map(str,args)],text=True,stderr=sp.DEVNULL,timeout=12)

def start(*args):
    before = time.perf_counter()
    p = sp.Popen([exe,*args],stderr=sp.PIPE,text=True,env={**os.environ, "BLOODSHOT_TIMINGS":"1"})
    while True:
        line = p.stderr.readline()
        if not line or time.perf_counter() - before > 10:
            raise RuntimeError("First frame missing")
        if line.startswith(("bloodshot.draw_ns","bloodshot.select_ns","bloodshot.preview_ready")):
            return p, 1000*(time.perf_counter()-before)

def stats(name, data):
    print(f"{name:44} {len(data):4}  {median(data):7.2f} ms  {quantiles(data,n=100,method='inclusive')[94]:7.2f} ms")

def startup(args, desc):
    results=[]
    for _ in range(16):
        p, t = start(*args)
        p.terminate()
        p.wait(timeout=4)
        results.append(t)
    stats(desc,results)

def drag(args, desc):
    p,_ = start(*args)
    try:
        time.sleep(.25)
        wid=x("search","--all","--onlyvisible","--pid",p.pid,"--name","Draw").splitlines()[0]
        x("windowfocus",wid)
        time.sleep(.2)
        def ticks(): return sum(map(int,Path(f"/proc/{p.pid}/stat").read_text().split()[13:15]))
        cpu = ticks()
        time.sleep(.5)
        cpu = (ticks()-cpu)*1000/os.sysconf("SC_CLK_TCK")
        print(f"Idle CPU time in 500 ms = {cpu:.1f} ms")
        command=["mousemove","--window",wid,200,300,"mousedown","1","sleep",".05"]
        for i in range(126):
            command += ["mousemove","--window",wid,240+4*i,330+i,"sleep",".008"]
        x(*command, "mouseup", "1")
        time.sleep(.35)
    finally:
        p.terminate()
        _,log = p.communicate(timeout=5)
    times=[int(s.split()[-1])/1e6 for s in log.splitlines() if s.startswith("bloodshot.draw_ns")]
    if len(times)<24:
        raise RuntimeError(f"Too few frames ({len(times)}).")
    stats(desc, times)

def selection():
    before=time.perf_counter()
    proc = sp.Popen([exe,"--area"],stderr=sp.PIPE,text=True,env={**os.environ,"BLOODSHOT_TIMINGS":"1"})
    try:
        while True:
            line=proc.stderr.readline()
            if line.startswith("bloodshot.select_ns"): break
            if not line: raise RuntimeError("No area selector")
        first = 1000*(time.perf_counter()-before)
        print(f"Launch to first selection overlay = {first:.2f} ms")
        time.sleep(.15)
        command=["mousemove",350,250,"mousedown",1,"sleep",".08"]
        for i in range(116):
            command += ["mousemove",440+26*i,350+12*i,"sleep",".01"]
        x(*command,"sleep",".35","key","Escape","mouseup",1)
        _,log=proc.communicate(timeout=4)
        assert proc.returncode==2
        ns=[int(s.split()[-1])/1e6 for s in log.splitlines() if s.startswith("bloodshot.select_ns")]
        assert len(ns)>24
        stats("Area overlay while dragging",ns)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()

def regions():
    proc,_=start("--sample")
    try:
        time.sleep(.15)
        wid=x("search","--all","--onlyvisible","--pid",proc.pid,"--name","Previews").splitlines()[0]
        released,opened=[],[]
        for _ in range(16):
            before=time.perf_counter()
            sp.run([exe],timeout=4,check=True)
            while True:
                line=proc.stderr.readline()
                if not line: raise RuntimeError("Missing selector")
                if line.startswith("bloodshot.select_ns"):
                    opened.append(1000*(time.perf_counter()-before))
                    break
            x("mousemove",350,220,"mousedown",1,"sleep",".04","mousemove",1310,820,"sleep",".05","mouseup",1)
            while True:
                line=proc.stderr.readline()
                if not line: raise RuntimeError("Missing preview")
                if line.startswith("bloodshot.preview_ns"):
                    released.append(int(line.split()[-1])/1e6)
                    break
            time.sleep(.04)
            x("mousemove","--window",wid,208,165,"click","1")
            time.sleep(.04)
            assert "HEIGHT=137" in x("getwindowgeometry","--shell",wid)
        stats("Shortcut to area selector, repeated",opened)
        stats("Release 960 × 600 area through preview",released)
    finally:
        proc.terminate()
        proc.wait(timeout=5)

def warm():
    proc,_=start("--sample")
    try:
        time.sleep(.16)
        wid=x("search","--all","--onlyvisible","--pid",proc.pid,"--name","Previews").splitlines()[0]
        def ticks(): return sum(map(int,Path(f"/proc/{proc.pid}/stat").read_text().split()[13:15]))
        cpu=ticks()
        time.sleep(1.0)
        print(f"Idle preview CPU time in 1 s = {(ticks()-cpu)*1000/os.sysconf('SC_CLK_TCK'):.1f} ms")
        samples=[]
        shortcuts=[]
        for _ in range(16):
            t=time.perf_counter()
            sp.run([exe,"--screen"],timeout=4,check=True)
            while True:
                line=proc.stderr.readline()
                if not line: raise RuntimeError("Capture exited")
                if line.startswith("bloodshot.preview_ns"):
                    samples.append(int(line.split()[-1])/1e6)
                    shortcuts.append(1000*(time.perf_counter()-t))
                    break
            time.sleep(.04)
            x("mousemove","--window",wid,208,165,"click","1")
            time.sleep(.05)
            assert "HEIGHT=137" in x("getwindowgeometry","--shell",wid)
        stats("Resident full screen through preview",samples)
        stats("Same capture including shortcut process",shortcuts)
    finally:
        proc.terminate()
        proc.wait(timeout=4)

print("3840 × 2160 Xvfb, 1200 × 860 drawing view    n      p50          p95")
startup([], "Launch through area selector paint")
startup(["--screen"], "Launch through full-screen preview paint")
drag(["--screen","--edit"], "Draw while dragging on 4K capture")
def export(dest, label):
    results=[]
    for i in range(10):
        t=time.perf_counter()
        sp.run([exe,"--screen","--output",f"{dest}/{i}.png"],check=True,capture_output=True,timeout=15)
        results.append(1000*(time.perf_counter()-t))
    stats(label,results)

with tempfile.TemporaryDirectory() as dest:
    export(dest,"Launch through PNG save, uniform 4K screen")
# Use the actual editor as a second, detailed source. No host window is captured.
background,_ = start("--sample","--edit")
try:
    time.sleep(.25)
    wid=x("search","--all","--onlyvisible","--pid",background.pid,"--name","Draw").splitlines()[0]
    x("windowmove",wid,0,0,"windowsize",wid,3840,2160,"mousemove",0,0)
    time.sleep(.45)
    with tempfile.TemporaryDirectory() as dest:
        export(dest,"Launch through PNG save, detailed 4K screen")
        if Path(dest,"0.png").stat().st_size < 250000:
            raise RuntimeError("Missing background")
    selection()
    warm()
    regions()
    startup(["--screen"], "Launch through preview, detailed 4K screen")
    drag(["--screen","--edit"], "Draw while dragging on detailed 4K capture")
finally:
    background.terminate()
    background.wait(timeout=5)
