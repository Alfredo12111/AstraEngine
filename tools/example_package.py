"""Make a portable package using the small, editable Resonance project."""
from pathlib import Path
import json
import zipfile

ROOT = Path(__file__).resolve().parents[1]
EXAMPLE = ROOT / 'examples' / 'Resonance.astra'

def build():
    scene = json.loads((ROOT/'scenes/resonance.json').read_text(encoding="utf-8"))
    for asset in scene["assets"]:
        if "file" in asset:
            asset["file"] = 'assets/crystal.gltf'
    listing = {
        "format":"astra.package", "version":1, "engine":2,
        "id":"resonance", "title":"Resonance", "subtitle":"Calibration armillary",
        "author":"Astra", "revision":"1.0", "entry":"resonance", "seconds":36,
        "description":"Follow the interlocking rings of a mechanical armillary around a suspended crystal."
    }
    files = {
        "manifest.json": json.dumps(listing, indent=2).encode(),
        "scene.json": json.dumps(scene, indent=2).encode(),
        "assets/crystal.gltf": (ROOT/'assets/models/crystal.gltf').read_bytes()
    }
    EXAMPLE.parent.mkdir(exist_ok=True)
    with zipfile.ZipFile(EXAMPLE, "w") as out:
        for name, payload in files.items():
            item = zipfile.ZipInfo(name, (2026,1,1,0,0,0))
            item.create_system = 3
            item.external_attr = 0o100644 << 16
            out.writestr(item, payload, compress_type=zipfile.ZIP_DEFLATED)

if __name__ == "__main__":
    build()
