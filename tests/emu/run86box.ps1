# run86box.ps1 - runs a test hard disk image in 86Box with LPTPAD on LPT1 (named pipe)
#   -Image      raw hard disk image (63 sectors, 16 heads)
#   -Pads       LPTPAD connections, e.g. "snes:10","psx:12:analog"
#   -State      LPTPAD state file (pad buttons)
#   -Seconds    run time before 86Box is stopped
#   -Machine    86Box machine (default p55t2p4: ASUS P/I-P55T2P4, Pentium 90, IDE autodetection)
# 86Box: -Box or BOX86 (default ..\etc\86box\86Box.exe next to the repository). The VM directory is next to the image.
param(
    [Parameter(Mandatory = $true)][string]$Image,
    [string[]]$Pads = @("snes:10", "snes:12"),
    [string]$State = "",
    [int]$Seconds = 60,
    [string]$Machine = "p55t2p4",
    [string]$CpuFamily = "pentium_p54c",
    [string]$CpuSpeed = "90000000",
    [string]$CpuMulti = "1.5",
    [string]$Hdc = "internal",
    [string]$Mem = "8192",
    [string]$Box = "",
    [string]$Pipe = "padtest",
    [int]$ShotEvery = 10,
    [switch]$Keys
)
$ErrorActionPreference = "Stop"
$Pads = @($Pads | ForEach-Object { $_ -split "," } | Where-Object { $_ })
$root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
if (-not $Box) { $Box = if ($env:BOX86) { $env:BOX86 } else { Join-Path $root "..\etc\86box\86Box.exe" } }
$Box = (Resolve-Path $Box).Path
$Image = (Resolve-Path $Image).Path
$vm = Join-Path (Split-Path $Image) ("vm-" + [IO.Path]::GetFileNameWithoutExtension($Image))
New-Item -ItemType Directory -Force $vm | Out-Null
$size = (Get-Item $Image).Length
$cyl = [int]($size / 512 / 63 / 16)
$cfg = @"
[General]
confirm_exit = 0
confirm_reset = 0
confirm_save = 0
sound_gain = 0

[Machine]
machine = $Machine
cpu_family = $CpuFamily
cpu_speed = $CpuSpeed
cpu_multi = $CpuMulti
mem_size = $Mem

[Video]
gfxcard = vga

[Input devices]
mouse_type = ps2

[Storage controllers]
hdc = $Hdc

[Hard disks]
hdd_01_parameters = 63, 16, $cyl, 0, ide
hdd_01_fn = $Image
hdd_01_ide_channel = 0:0

[Floppy and CD-ROM drives]
fdd_01_type = 35_2hd
fdd_02_type = none

[Ports (COM & LPT)]
lpt1_enabled = 1
lpt1_device = pipe

[Named Pipe (LPT) #1]
lpt_mode = 0
path = $Pipe
reconnect = 1
"@
Set-Content -Path (Join-Path $vm "86box.cfg") -Value $cfg -Encoding ASCII
$lptpad = Join-Path $root "bin\TEST\LPTPAD.EXE"
$args = @("-p", $Pipe) + $(if ($State) { @("-s", (Resolve-Path $State).Path) } else { @() }) + $(if ($Keys) { @("-k") } else { @() }) + $Pads
$log = Join-Path $vm "lptpad.log"
$pad = Start-Process -FilePath $lptpad -ArgumentList $args -PassThru -WindowStyle Hidden -RedirectStandardOutput $log
Start-Sleep -Milliseconds 500
$emu = Start-Process -FilePath $Box -ArgumentList @("-P", "`"$vm`"") -PassThru
$deadline = (Get-Date).AddSeconds($Seconds)
$n = 0
# first boot: the BIOS stops at "CMOS checksum error, press F1"; 86Box saves the CMOS on exit
$firstboot = -not (Get-ChildItem (Join-Path $vm "nvr") -ErrorAction SilentlyContinue)
if ($firstboot) {
    Start-Sleep -Seconds 8
    foreach ($i in 1..3) {
        & (Join-Path $PSScriptRoot "sendkey.ps1") -ProcessId $emu.Id -Scan 0x3B
        Start-Sleep -Seconds 2
    }
}
while (-not $emu.HasExited -and (Get-Date) -lt $deadline) {
    Start-Sleep -Seconds $ShotEvery
    if ($emu.HasExited) { break }
    $n++
    try { & (Join-Path $PSScriptRoot "shot.ps1") -ProcessId $emu.Id -Out (Join-Path $vm ("shot{0:d2}.png" -f $n)) } catch { }
}
if (-not $emu.HasExited) {
    $emu.CloseMainWindow() | Out-Null
    if (-not $emu.WaitForExit(8000)) { Stop-Process -Id $emu.Id -Force }
}
Stop-Process -Id $pad.Id -Force -ErrorAction SilentlyContinue
Get-Content $log -ErrorAction SilentlyContinue | Select-Object -First 20
