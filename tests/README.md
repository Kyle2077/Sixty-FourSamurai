# SS64 regression checks

For standalone checks without launching either game, set `SS64_TOOLS` to the unpacked toolchain directory. Run these commands from the checkout root.

```powershell
./tests/combos.ps1
& "$env:SS64_TOOLS\clang\bin\x86_64-w64-mingw32-clang++.exe" -std=c++17 -O2 -static tests/stage_scroll.cpp -o lab/test-stage-scroll.exe
./lab/test-stage-scroll.exe
```

## Live game checks

Run the repository's build.ps1 first. Live replays use lab/buildLocal. Run tests from the repository root with Python 3. Some comparisons also use Pillow and NumPy.

```powershell
./tests/geometry.ps1
python tools/interpolation_test.py ./lab/buildLocal/SamuraiShodown64.exe
python tests/sanren.py live fast p2
python tests/gekko.py live 0B
python tests/hitstun.py live haoh-fast gen-fast gen-turn-2-fast gen-turn-no-b
python tests/super_inputs.py live
```

The interpolation check opens two muted windows and compares the HD pose cadence, hit timing and final RAM fingerprints with 60 FPS off and on. It uses temporary output and leaves player settings and save memory untouched.

The PowerShell checks use the SS64_TOOLS toolchain. Replays write local results under lab. The historical comparison and inventory tools require separately captured reference frames, logs or model indexes. These local fixtures are excluded from the repository. The standalone water preview under preview/water has its own build script.
