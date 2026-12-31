"""Compare file capture with an actual selection on a private Xvfb display."""
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

if os.environ.get("BLOODSHOT_TEST_X11") != "1" or not os.environ.get("DISPLAY"):
    raise SystemExit("Run ./check.sh --x11 to start a private display.")

binary = Path("build/bloodshot").resolve()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    env = dict(os.environ, HOME=tmp, XDG_CONFIG_HOME=tmp, BLOODSHOT_DIR=tmp)
    env.pop("WAYLAND_DISPLAY", None)
    env["XDG_SESSION_TYPE"] = "x11"

    def capture(*args, error=None):
        process = subprocess.run([binary, *args, "--json"], cwd=root, env=env,
                                 capture_output=True, timeout=5)
        result = json.loads(process.stdout)
        assert process.returncode == (1 if error else 0), process
        if error:
            assert not result["ok"] and result["error"] == error, result
        return result

    # The CLI must reject malformed options before it tries to open the display.
    display = env.pop("DISPLAY")
    capture("-o", "bad.png", "--region", "0,0,0,1", error="invalid_arguments")
    capture("-o", "bad.png", error="capture_failed")
    env["DISPLAY"] = display
    assert capture("-o", "all.png") == dict(ok=True, path="all.png", width=800, height=600)
    assert capture("--region", "799,599,1,1", "-o", "edge.png")["width"] == 1
    path = 'a "quoted" 한글.png'
    result = capture("-o", path, "--region", "13,21,301,157")
    assert result == dict(ok=True, path=path, width=301, height=157), result
    image = (root / path).read_bytes()
    assert image[:8] == b"\x89PNG\r\n\x1a\n"
    assert struct.unpack(">II", image[16:24]) == (301, 157)
    assert (root / path).stat().st_mode & 0o077 == 0
    capture("-o", path, error="file_exists")
    assert (root / path).read_bytes() == image
    capture("-o", "bad.png", "--region", "799,599,2,1", error="out_of_bounds")
    assert not (root / "bad.png").exists()
    capture("-o", "missing/file.png", error="save_failed")

    def mouse(*args):
        return subprocess.check_output(["xdotool", *args], env=env, timeout=5, text=True).strip()

    # Select the same area and save it from the preview. Xvfb's pattern exposes offset errors.
    with subprocess.Popen([binary, "--area"], cwd=root, env=env) as app:
        try:
            mouse("search", "--sync", "--onlyvisible", "--name", "^Bloodshot Select$")
            mouse("mousemove", "13", "21", "mousedown", "1", "mousemove", "314", "178", "mouseup", "1")
            win = mouse("search", "--sync", "--onlyvisible", "--name", "^Bloodshot Previews$")
            mouse("mousemove", "--window", win, "112", "135", "click", "1")
            mouse("mousemove", "--window", win, "202", "135", "click", "1")
            assert app.wait(timeout=5) == 0
        finally:
            if app.poll() is None:
                app.kill()
    saved, = root.glob("Bloodshot-*.png")
    assert saved.read_bytes() == image, "CLI and interactive selection differ"
    print("X11 passed. File capture matches the selected area.")
