$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$cc=Join-Path $env:SS64_TOOLS 'clang\bin\x86_64-w64-mingw32-clang++.exe'
New-Item -ItemType Directory -Force -Path lab |Out-Null
foreach($name in 'normal','sweep'){
 & $cc -std=c++17 -O2 -static "tests/$name.cpp" -o "lab/$name.exe"
 if ($LASTEXITCODE){throw "$name compile failed"}
 & "./lab/$name.exe"
 if ($LASTEXITCODE){throw "$name geometry failed"}
}
