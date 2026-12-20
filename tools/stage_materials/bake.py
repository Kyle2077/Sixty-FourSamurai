"""Build the local SS64 stage materials. Requires Python 3 and NumPy."""
import argparse
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--output", type=Path, required=True, help="Folder with the game executable")
parser.add_argument("--rom-dir", type=Path, help="Unpacked sams64 folder for snow, maple materials, leaf positions and local grass placements")
args = parser.parse_args()
target = args.output.resolve()
target.mkdir(parents=True, exist_ok=True)
jobs = [("wood.py", "bridge.wood", 2048), ("firefly_material.py", "firefly.ground", 4096),
        ("torii_material.py", "torii.ground", 4096), ("rooms.py", "rooms.ground", 4096),
        ("terrain.py", "terrain.ground", 4096), ("inn.py", "inn.ground", 4096)]
with TemporaryDirectory(dir=target) as temp:
    for script, name, height in jobs:
        subprocess.run([sys.executable, here / script], cwd=temp, check=True)
        if (Path(temp) / name).stat().st_size != 4096 * height * 4 + 8:
            raise ValueError(name)
    if args.rom_dir:
        subprocess.run([sys.executable, here / "maple.py", args.rom_dir.resolve()], cwd=temp, check=True)
        subprocess.run([sys.executable, here / "snow.py", args.rom_dir.resolve(), "snow.ground"], cwd=temp, check=True)
        for name, magic, length in [("snow.ground", b"SS64ICE1", 4096**2*4+8),
                                    ("maple.ground", b"SS64MPL1", 4096**2*4+8),
                                    ("maple.leaves", b"SS64LEF1", 15573616)]:
            file=Path(temp)/name
            with file.open("rb") as stream:
                if stream.read(8)!=magic or file.stat().st_size!=length:
                    raise ValueError(name)
        roots = here.parents[1] / "recomp/runtime/grass_roots.h"
        subprocess.run([sys.executable, here / "roots.py", args.rom_dir.resolve(),
                        Path(temp) / "grass_roots.h"], cwd=temp, check=True)
        roots.write_bytes((Path(temp) / "grass_roots.h").read_bytes())
        origins = roots.with_name("maple_origins.h")
        origins.write_bytes((Path(temp) / origins.name).read_bytes())
        for name in ("maple.ground","maple.leaves","snow.ground"):
            (Path(temp)/name).replace(target/name)
        print("Rebuild after generating", roots, origins)
    for _, name, _ in jobs:
        (Path(temp) / name).replace(target / name)
