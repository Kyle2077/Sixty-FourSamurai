# SS64 regression checks

Run the repository's build.ps1 first. Live replays use lab/buildLocal. Run tests from the repository root with Python 3. Some comparisons also use Pillow and NumPy.

```powershell
./tests/combos.ps1
./tests/geometry.ps1
python tests/sanren.py live fast p2
python tests/gekko.py live 0B
python tests/hitstun.py live haoh-fast gen-fast gen-turn-2-fast gen-turn-no-b
python tests/super_inputs.py live
```

The PowerShell checks use the SS64_TOOLS toolchain. Replays write local results under lab. The historical comparison and inventory tools require separately captured reference frames, logs or model indexes. These local fixtures are excluded from the repository. The standalone water preview under preview/water has its own build script.
