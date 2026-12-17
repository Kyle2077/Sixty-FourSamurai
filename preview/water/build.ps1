param([string]$Compiler='x86_64-w64-mingw32-clang++.exe')
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    & $Compiler -O2 -std=c++17 -Wall -static -mwindows main.cpp -o WaterJet.exe -ld3d11 -ld3dcompiler -ldxgi -ldxguid -luser32 -lgdi32
    if ($LASTEXITCODE) { throw 'Compilation failed' }
} finally { Pop-Location }
