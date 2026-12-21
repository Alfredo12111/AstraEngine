"""Prepare real character plates and short motion samples for the Windows library.

The renderer supplies every character, mask and foreground. This script only
checks and compresses the binary stream. No screenshot or video decoding.
"""
from argparse import ArgumentParser
import gzip
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
LIB = ROOT / "assets/library"
HEADER = struct.Struct("<8s8I")
# Curated instants. All other cameras use the first point on the path.
MOMENTS = json.loads((LIB / "moments.json").read_bytes())

def verify(raw, expected):
    ident, width, height, gw, gh, cols, rows, count, fps = HEADER.unpack_from(raw)
    if ident != b"ASTRAPV1" or count != expected or not 1 <= fps <= 144:
        raise ValueError("Invalid preview header")
    start = HEADER.size + 95 * gw * gh
    size = cols * rows * 4
    if cols != width // gw or rows != height // gh or len(raw) != start + size*count:
        raise ValueError("Truncated grid")
    cells = raw[start::4]
    if min(cells) < 32 or max(cells) > 126:
        raise ValueError("Non-printable character")
    if count > 1 and raw[start:start+size] == raw[-size:]:
        raise ValueError("Motion sample is frozen")
    return HEADER.pack(ident, width, height, gw, gh, cols, rows, 1, fps) + raw[HEADER.size:start+size]

def publish(dest, data):
    temp = dest.with_suffix(dest.suffix + ".tmp")
    temp.write_bytes(data)
    os.replace(temp, dest)

def build(o):
    listings = json.loads((LIB / "index.json").read_bytes())["scenes"]
    (ROOT / "out").mkdir(exist_ok=True)
    for item in listings:
        scene = item["id"]
        if o.scene and o.scene != scene:
            continue
        if not re.fullmatch("[a-z0-9_-]+", scene):
            raise ValueError("Unsafe scene id")
        directory = LIB / "previews" / scene
        directory.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT / "out") as scratch:
            output = Path(scratch) / "reel.acells"
            params = ["--scene", scene]
            descriptor = subprocess.check_output([o.exe, "describe", *params], cwd=ROOT)
            details = json.loads(descriptor)
            cameras = details["cameras"]
            if not {item["entry"], item["wallpaper"]}.issubset({c["id"] for c in cameras}):
                raise ValueError("Listing refers to unknown camera")
            for i, camera in enumerate(cameras):
                view = camera["id"]
                motion = item["entry"] == view
                if o.view and o.view != view:
                    continue
                count = 120 if motion else 1
                instant = MOMENTS.get(scene, {}).get(view, 0)
                print(scene, view, instant, flush=True)
                subprocess.run([o.exe, "preview", *params, "--backend", o.backend, "--preset", view,
                                "--time", str(instant), "--width", "1920", "--height", "1080",
                                "--glyph-width", "5", "--glyph-height", "9", "--quality", "fine",
                                "--spp", "5", "--fps", "15", "--frames", str(count),
                                "--output", output, "--overwrite"], cwd=ROOT, check=True)
                raw = output.read_bytes()
                first = verify(raw, count)
                publish(directory / f"{i:02}.agz", gzip.compress(first, compresslevel=6, mtime=0))
                if motion:
                    publish(directory / "motion.agz", gzip.compress(raw, compresslevel=6, mtime=0))
            publish(directory / "scene.json", descriptor.replace(b"\r\n", b"\n"))

if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=ROOT / ".build/release/ascii-render.exe")
    parser.add_argument("--backend", choices=["vulkan", "auto", "cpu"], default="vulkan")
    parser.add_argument("--scene")
    parser.add_argument("--view")
    build(parser.parse_args())
