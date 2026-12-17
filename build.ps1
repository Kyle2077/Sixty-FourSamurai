param(
    [Parameter(Mandatory)][string]$Rom,
    [Parameter(Mandatory)][string]$Bios,
    [string]$Tools = $env:SS64_TOOLS,
    [int]$Jobs = 0
)
$ErrorActionPreference = 'Stop'
if (!$Tools) { throw 'Set SS64_TOOLS or pass -Tools with the unpacked setup files folder.' }
$dest = Join-Path $PSScriptRoot 'lab\buildLocal'
& "$Tools\python\python.exe" "$PSScriptRoot\tools\install\build_from_rom.py" --game sams64 --rom $Rom --bios $Bios --dest $dest --n64recomp "$Tools\n64recomp" --clang "$Tools\clang\bin" --jobs $Jobs
if ($LASTEXITCODE) { throw 'SS64 build failed' }
