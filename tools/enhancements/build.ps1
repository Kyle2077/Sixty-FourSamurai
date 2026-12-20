param(
    [Parameter(Mandatory)][string]$Payload,
    [Parameter(Mandatory)][string]$Clang,
    [Parameter(Mandatory)][string]$Wix,
    [Parameter(Mandatory)][string]$WixUI
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$payloadDir = (Resolve-Path -LiteralPath $Payload).Path
$compiler = (Resolve-Path -LiteralPath $Clang).Path
$tool = (Resolve-Path -LiteralPath $Wix).Path
$ui = (Resolve-Path -LiteralPath $WixUI).Path
$out = Join-Path $repo 'lab\enhancements'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$licenses = @((Get-Item "$repo\LICENSE.md")) + @(Get-ChildItem "$repo\licenses\*.txt" | Sort-Object Name)
$text = ($licenses | ForEach-Object { [IO.File]::ReadAllText($_.FullName) }) -join "`n`n"
[IO.File]::WriteAllText("$out\SS64-Enhancements-Licenses.txt", $text, [Text.UTF8Encoding]::new($true))
Push-Location $out
try {
    & $compiler -std=c++17 -O2 -static -shared -s -DUNICODE -D_UNICODE "$PSScriptRoot\actions.cpp" -o actions.dll -lmsi -lshell32 -lole32 -luser32
    if ($LASTEXITCODE) { throw 'Custom action compilation failed' }
    & dotnet $tool build "$PSScriptRoot\enhance.wxs" -d "Payload=$payloadDir" -arch x64 -ext $ui -culture zh-CN -out 64samurai_enhence.msi -intermediateFolder obj
    if ($LASTEXITCODE) { throw 'WiX build failed' }
    Get-FileHash 64samurai_enhence.msi
} finally {
    Pop-Location
}
