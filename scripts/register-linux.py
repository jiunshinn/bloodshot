#!/usr/bin/env python3
"""Create a per-user application menu entry for a local Bloodshot folder."""
import argparse
import os
from pathlib import Path
import re
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--remove", action="store_true", help="Remove the entry for this folder")
args = parser.parse_args()
root = Path(__file__).resolve().parent
exe = root / "bloodshot"
if not (root / "packaging").is_dir():
    root = root.parent
    exe = root / "build" / "bloodshot"

name = "app.bloodshot.Bloodshot.desktop"
icon = root / "assets" / "logo.svg"
data = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local" / "share")
dest = data / "applications" / name
if not data.is_absolute():
    sys.exit("Set XDG_DATA_HOME to an absolute path.")
if not args.remove and (not os.access(exe, os.X_OK) or not icon.is_file()):
    sys.exit("Extract the full package or build Bloodshot first.")
if any(char in str(root) for char in "\r\n\t"):
    sys.exit("Use a folder name without control characters.")

# Exec uses desktop field codes and a second escape pass for quoted arguments.
program = re.sub(r'([\x60"$\\])', lambda m: "\\" + m[1], str(exe))
program = '"' + program.replace("\\", "\\\\").replace("%", "%%") + '"'
entry = (root / "packaging" / name).read_text(encoding="utf-8")
entry = entry.replace("TryExec=bloodshot", "TryExec=" + str(exe).replace("\\","\\\\"))
entry = entry.replace("Icon=app.bloodshot.Bloodshot", "Icon=" + str(icon).replace("\\","\\\\"))
entry = entry.replace("\nExec=bloodshot ", "\nExec=" + program + " ")
content = entry.encode("utf-8")

if dest.is_symlink() or (dest.exists() and dest.read_bytes() != content):
    sys.exit(f"Another entry exists at {dest}. Leave it in place or remove it first.")
if args.remove:
    if dest.exists():
        dest.unlink()
        print(f"Removed {dest}")
else:
    dest.parent.mkdir(parents=True, exist_ok=True)
    if not dest.exists():
        with dest.open("xb") as handle:
            handle.write(content)
    print(f"Registered {exe} in {dest}")
