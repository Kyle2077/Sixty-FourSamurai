$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$files = $env:SS64_TOOLS
if (!$files) { throw 'Set SS64_TOOLS to the unpacked setup files folder.' }
New-Item -ItemType Directory -Force -Path lab | Out-Null
& "$files\python\python.exe" tools/make_recomp_header.py "$files\n64recomp\recomp.h" recomp/runtime/recomp_mem_section.txt lab/recomp.h
if ($LASTEXITCODE) { throw 'Header generation failed' }
& "$files\clang\bin\x86_64-w64-mingw32-clang++.exe" -std=c++17 -O2 -static -Ilab -Irecomp/runtime tests/combos.cpp -o lab/combos.exe -ldinput8 -ldxguid -lole32 -luser32
if ($LASTEXITCODE) { throw 'Combo test compile failed' }
& .\lab\combos.exe
if ($LASTEXITCODE) { throw 'Combo test failed' }
