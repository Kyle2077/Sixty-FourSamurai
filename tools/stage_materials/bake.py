"""Build the local SS64 stage materials. Requires Python 3 and NumPy."""
import argparse
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--output", type=Path, required=True, help="Folder with the game executable")
parser.add_argument("--rom-dir", type=Path, help="Unpacked sams64 folder for optional local grass placements")
args = parser.parse_args()
target = args.output.resolve()
target.mkdir(parents=True, exist_ok=True)
jobs = [("wood.py", "bridge.wood", 2048), ("firefly_material.py", "firefly.ground", 4096),
        ("torii_material.py", "torii.ground", 4096)]
with TemporaryDirectory(dir=target) as temp:
    for script, name, height in jobs:
        subprocess.run([sys.executable, here / script], cwd=temp, check=True)
        if (Path(temp) / name).stat().st_size != 4096 * height * 4 + 8:
            raise ValueError(name)
    if args.rom_dir:
        roots = here.parents[1] / "recomp/runtime/grass_roots.h"
        subprocess.run([sys.executable, here / "roots.py", args.rom_dir.resolve(),
                        Path(temp) / "grass_roots.h"], cwd=temp, check=True)
        roots.write_bytes((Path(temp) / "grass_roots.h").read_bytes())
        print("Rebuild after generating", roots)
    for _, name, _ in jobs:
        (Path(temp) / name).replace(target / name)
