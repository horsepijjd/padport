# vmctl.ps1 - drives a test machine in 86Box step by step (interactive installs and demos)
#   vmctl start -Name N -Image IMG [-Mem KB] [-CpuSpeed HZ -CpuMulti M] [-Pads ...] [-State FILE]
#   vmctl shot  -Name N [-Out FILE]          screenshot (default obj\vm\vm-N\now.png)
#   vmctl keys  -Name N -Keys "enter,f8,alt+f4,tab*3"   keys by name, '*n' repeats
#   vmctl type  -Name N -Text "hello"         types text (US layout)
#   vmctl stop  -Name N                        closes 86Box (saves the CMOS) and LPTPAD
# 86Box: BOX86 (path of 86Box.exe), default ..\etc\86box\86Box.exe next to the repository
param(
    [Parameter(Mandatory = $true, Position = 0)][ValidateSet("start", "shot", "keys", "type", "stop")][string]$Cmd,
    [Parameter(Mandatory = $true)][string]$Name,
    [string]$Image = "",
    [string]$Mem = "32768",
    [string]$CpuSpeed = "200000000",
    [string]$CpuMulti = "3",
    [string]$Pads = "snes:10",
    [string]$State = "",
    [string]$Keys = "",
    [string]$Text = "",
    [string]$Out = "",
    [int]$Delay = 120,
    [string]$Floppy = ""
)
$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$vm = Join-Path $root "obj\vm\vm-$Name"
$pidfile = Join-Path $vm "pids.txt"

Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class VK {
    [StructLayout(LayoutKind.Sequential)] public struct KEYBDINPUT { public ushort vk, scan; public uint flags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Explicit, Size = 40)] public struct INPUT { [FieldOffset(0)] public uint type; [FieldOffset(8)] public KEYBDINPUT ki; }
    [DllImport("user32.dll")] public static extern uint SendInput(uint n, INPUT[] i, int size);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr p);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool f);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, IntPtr extra);
    public static void Front(IntPtr h) {
        if (GetForegroundWindow() == h) return;
        uint fg = GetWindowThreadProcessId(GetForegroundWindow(), IntPtr.Zero), me = GetCurrentThreadId();
        keybd_event(0x12, 0, 0, IntPtr.Zero); keybd_event(0x12, 0, 2, IntPtr.Zero);
        AttachThreadInput(me, fg, true);
        ShowWindow(h, 9);
        SetForegroundWindow(h);
        AttachThreadInput(me, fg, false);
    }
    public static void Scan(ushort scan, bool ext, bool up) {
        INPUT[] i = new INPUT[1];
        i[0].type = 1; i[0].ki.scan = scan; i[0].ki.flags = 8u | (ext ? 1u : 0u) | (up ? 2u : 0u);
        SendInput(1, i, Marshal.SizeOf(typeof(INPUT)));
    }
}
"@

# set 1 scan codes; e = extended
$sc = @{
    esc = 0x01; '1' = 0x02; '2' = 0x03; '3' = 0x04; '4' = 0x05; '5' = 0x06; '6' = 0x07; '7' = 0x08; '8' = 0x09; '9' = 0x0A; '0' = 0x0B
    minus = 0x0C; equals = 0x0D; backspace = 0x0E; tab = 0x0F; q = 0x10; w = 0x11; e = 0x12; r = 0x13; t = 0x14; y = 0x15; u = 0x16
    i = 0x17; o = 0x18; p = 0x19; lbracket = 0x1A; rbracket = 0x1B; enter = 0x1C; ctrl = 0x1D; a = 0x1E; s = 0x1F; d = 0x20; f = 0x21
    g = 0x22; h = 0x23; j = 0x24; k = 0x25; l = 0x26; semicolon = 0x27; quote = 0x28; grave = 0x29; shift = 0x2A; backslash = 0x2B
    z = 0x2C; x = 0x2D; c = 0x2E; v = 0x2F; b = 0x30; n = 0x31; m = 0x32; comma = 0x33; period = 0x34; slash = 0x35; rshift = 0x36
    alt = 0x38; space = 0x39; caps = 0x3A; f1 = 0x3B; f2 = 0x3C; f3 = 0x3D; f4 = 0x3E; f5 = 0x3F; f6 = 0x40; f7 = 0x41; f8 = 0x42
    f9 = 0x43; f10 = 0x44; f11 = 0x57; f12 = 0x58
}
$ext = @{ up = 0x48; down = 0x50; left = 0x4B; right = 0x4D; home = 0x47; end = 0x4F; pgup = 0x49; pgdn = 0x51; insert = 0x52; delete = 0x53; rctrl = 0x1D; ralt = 0x38 }

function Get-Emu {
    if (-not (Test-Path $pidfile)) { throw "VM $Name not started" }
    $p = Get-Content $pidfile
    return Get-Process -Id ([int]$p[0])
}

function Send-Combo([string]$combo) {
    $parts = $combo.ToLower().Split('+')
    $codes = New-Object System.Collections.ArrayList
    foreach ($k in $parts) {
        if ($sc.ContainsKey($k)) { [void]$codes.Add(@($sc[$k], $false)) }
        elseif ($ext.ContainsKey($k)) { [void]$codes.Add(@($ext[$k], $true)) }
        else { throw "unknown key $k" }
    }
    foreach ($c in $codes) { [VK]::Scan([uint16]$c[0], [bool]$c[1], $false); Start-Sleep -Milliseconds 40 }
    $codes.Reverse()
    foreach ($c in $codes) { [VK]::Scan([uint16]$c[0], [bool]$c[1], $true); Start-Sleep -Milliseconds 40 }
    Start-Sleep -Milliseconds $Delay
}

switch ($Cmd) {
    "start" {
        New-Item -ItemType Directory -Force (Join-Path $vm "nvr") | Out-Null
        if (-not (Test-Path (Join-Path $vm "nvr\p55t2p4.nvr"))) { Copy-Item (Join-Path $PSScriptRoot "p55t2p4.nvr") (Join-Path $vm "nvr\") }
        $img = (Resolve-Path $Image).Path
        $cyl = [int]((Get-Item $img).Length / 512 / 63 / 16)
        $cfg = @"
[General]
confirm_exit = 0
confirm_reset = 0
confirm_save = 0

[Machine]
machine = p55t2p4
cpu_family = pentium_p54c
cpu_speed = $CpuSpeed
cpu_multi = $CpuMulti
mem_size = $Mem

[Video]
gfxcard = vga

[Input devices]
mouse_type = ps2

[Storage controllers]
hdc = internal

[Hard disks]
hdd_01_parameters = 63, 16, $cyl, 0, ide
hdd_01_fn = $img
hdd_01_ide_channel = 0:0

[Floppy and CD-ROM drives]
fdd_01_type = 35_2hd$(if ($Floppy) { "`nfdd_01_fn = " + (Resolve-Path $Floppy).Path } else { "" })
fdd_02_type = none

[Ports (COM & LPT)]
lpt1_enabled = 1
lpt1_device = pipe

[Named Pipe (LPT) #1]
lpt_mode = 0
path = pad-$Name
reconnect = 1
"@
        Set-Content -Path (Join-Path $vm "86box.cfg") -Value $cfg -Encoding ASCII
        $padargs = @("-p", "pad-$Name") + $(if ($State) { @("-s", (Resolve-Path $State).Path) } else { @() }) + @($Pads -split ",")
        $pad = Start-Process -FilePath (Join-Path $root "bin\TEST\LPTPAD.EXE") -ArgumentList $padargs -PassThru -WindowStyle Hidden -RedirectStandardOutput (Join-Path $vm "lptpad.log")
        Start-Sleep -Milliseconds 500
        $box = if ($env:BOX86) { $env:BOX86 } else { Join-Path $root "..\etc\86box\86Box.exe" }
        $box = (Resolve-Path $box).Path
        $emu = Start-Process -FilePath $box -ArgumentList @("-P", "`"$vm`"") -PassThru
        Set-Content $pidfile @($emu.Id, $pad.Id)
        "started 86Box $($emu.Id), LPTPAD $($pad.Id)"
    }
    "shot" {
        $emu = Get-Emu
        if (-not $Out) { $Out = Join-Path $vm "now.png" }
        if (-not [IO.Path]::IsPathRooted($Out)) { $Out = Join-Path (Get-Location).Path $Out }
        & (Join-Path $PSScriptRoot "shot.ps1") -ProcessId $emu.Id -Out $Out
        $Out
    }
    "keys" {
        $emu = Get-Emu
        [VK]::Front($emu.MainWindowHandle)
        Start-Sleep -Milliseconds 200
        foreach ($k in ($Keys -split ',')) {
            $k = $k.Trim()
            $n = 1
            if ($k -match '^(.*)\*(\d+)$') { $k = $matches[1]; $n = [int]$matches[2] }
            for ($i = 0; $i -lt $n; $i++) { Send-Combo $k }
        }
    }
    "type" {
        $emu = Get-Emu
        [VK]::Front($emu.MainWindowHandle)
        Start-Sleep -Milliseconds 200
        $shifted = @{ '!' = '1'; '@' = '2'; '#' = '3'; '$' = '4'; '%' = '5'; '^' = '6'; '&' = '7'; '*' = '8'; '(' = '9'; ')' = '0'; '_' = 'minus'; '+' = 'equals'; ':' = 'semicolon'; '"' = 'quote'; '<' = 'comma'; '>' = 'period'; '?' = 'slash'; '{' = 'lbracket'; '}' = 'rbracket'; '|' = 'backslash'; '~' = 'grave' }
        $plain = @{ ' ' = 'space'; '-' = 'minus'; '=' = 'equals'; ';' = 'semicolon'; "'" = 'quote'; ',' = 'comma'; '.' = 'period'; '/' = 'slash'; '[' = 'lbracket'; ']' = 'rbracket'; '\' = 'backslash'; '`' = 'grave' }
        foreach ($ch in $Text.ToCharArray()) {
            $s = [string]$ch
            if ($s -cmatch '[A-Z]') { Send-Combo ("shift+" + $s.ToLower()) }
            elseif ($s -match '[a-z0-9]') { Send-Combo $s }
            elseif ($plain.ContainsKey($s)) { Send-Combo $plain[$s] }
            elseif ($shifted.ContainsKey($s)) { Send-Combo ("shift+" + $shifted[$s]) }
        }
    }
    "stop" {
        if (Test-Path $pidfile) {
            $p = Get-Content $pidfile
            $emu = Get-Process -Id ([int]$p[0]) -ErrorAction SilentlyContinue
            if ($emu) { $emu.CloseMainWindow() | Out-Null; if (-not $emu.WaitForExit(10000)) { Stop-Process -Id $emu.Id -Force } }
            Stop-Process -Id ([int]$p[1]) -Force -ErrorAction SilentlyContinue
            Remove-Item $pidfile
        }
        "stopped"
    }
}
