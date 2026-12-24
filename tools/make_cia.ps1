# Builds nt3ds_runtime.cia from the ELF. Needs makerom and bannertool (put them in tools\cia\ or on PATH).
# Usage: powershell -File tools\make_cia.ps1 [-Audio meta\banner.wav]
param([string]$Audio = "meta\banner.wav", [string]$Cgfx = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
function Find-Tool($name) {
    $local = Join-Path $root "tools\cia\$name.exe"
    if (Test-Path $local) { return $local }
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    throw "No encuentro $name. Colocalo en tools\cia\ o en el PATH."
}
$makerom = Find-Tool "makerom"
$bannertool = Find-Tool "bannertool"
if (-not (Test-Path "nt3ds_runtime.elf")) { throw "Falta nt3ds_runtime.elf: compila primero con make." }
New-Item -ItemType Directory -Force "build\cia" | Out-Null
# -Cgfx <file>: animated 3D banner. Without it, the flat image (the safe fallback).
$image = if ($Cgfx) { @("-ci", $Cgfx) } else { @("-i", "meta\banner.png") }
$bnrArgs = @("makebanner") + $image + @("-o", "build\cia\banner.bnr")
if (Test-Path $Audio) { $bnrArgs += @("-a", $Audio) } else { $bnrArgs += @("-ca", "") ; Write-Warning "Sin audio: $Audio no existe." }
& $bannertool @bnrArgs
if ($LASTEXITCODE -ne 0) { throw "bannertool makebanner fallo" }
& $bannertool makesmdh -i meta\icon.png -s "Nuclear Throne 3DS" -l "Nuclear Throne for Nintendo 3DS" -p "NessunaFiore" -o build\cia\icon.icn
if ($LASTEXITCODE -ne 0) { throw "bannertool makesmdh fallo" }
& $makerom -f cia -o nt3ds_runtime.cia -elf nt3ds_runtime.elf -rsf meta\nt3ds.rsf -icon build\cia\icon.icn -banner build\cia\banner.bnr -exefslogo -target t -DAPP_ROMFS=romfs
if ($LASTEXITCODE -ne 0) { throw "makerom fallo" }
Get-Item nt3ds_runtime.cia | Select-Object Name, Length
