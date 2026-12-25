# runwin30.ps1 -Name NAME -Batch FILE.bat [-Display vga|cga|mcga256] [-Joy2 DEVICE] [-Seconds N]
# builds a FreeDOS + Windows 3.0 MME image with PADPORT and JOYTEST, runs it in 86Box with LPTPAD
# (SNES pad on pin 10 holding B + Start) and prints C:\TEST\JOYTEST.LOG
param(
    [Parameter(Mandatory = $true)][string]$Name,
    [Parameter(Mandatory = $true)][string]$Batch,
    [string]$Display = "vga",
    [string]$Joy2 = "snes, lpt1, 10, delay=3000, sync",
    [int]$Seconds = 120,
    [string]$State = "tests\emu\st_snes.txt",
    [string]$Pads = "snes:10",
    [string]$Os = "win30",
    [switch]$MsDos
)
$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
Set-Location $root
$img = "obj/vm/$Name.img"
$bat = ($Batch -replace '\\', '/')
$dosenv = if ($MsDos -or $Os -eq "wfw") { "MSDOS=1" } else { "MSDOS=" }
$mkwin = if ($Os -eq "wfw") { "tests/emu/mkwfw.sh $img" } else { "tests/emu/mkwin30.sh $img $Display" }
wsl -e bash -c "cd '$($root -replace '\\','/' -replace '^C:','/mnt/c')' && $dosenv bash tests/emu/mkdosimg.sh $img $bat bin/TEST/JOYTEST.EXE >/dev/null && PADPORT2='$Joy2' bash $mkwin >/dev/null"
$vm = "obj\vm\vm-$Name"
New-Item -ItemType Directory -Force "$vm\nvr" | Out-Null
Copy-Item tests\emu\p55t2p4.nvr "$vm\nvr\" -Force
& (Join-Path $PSScriptRoot "run86box.ps1") -Image $img -Pads $Pads -State $State -Seconds $Seconds -ShotEvery 15 | Out-Null
wsl -e bash -c "export MTOOLS_SKIP_CHECK=1; ~/qemu-local/root/usr/bin/mtype -i '$($root -replace '\\','/' -replace '^C:','/mnt/c')/$img@@32256' ::/TEST/JOYTEST.LOG ::/TEST/DONE.TXT"
