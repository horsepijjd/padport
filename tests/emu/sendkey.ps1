# sendkey.ps1 -ProcessId N -Scan 0x3B [-Ext] - brings the main window of a process to the
# front and sends one key (set 1 scan code) with SendInput, e.g. F1 = 0x3B, Enter = 0x1C
param([Parameter(Mandatory = $true)][int]$ProcessId, [Parameter(Mandatory = $true)][int]$Scan, [switch]$Ext)
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class KS {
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
        uint fg = GetWindowThreadProcessId(GetForegroundWindow(), IntPtr.Zero), me = GetCurrentThreadId();
        keybd_event(0x12, 0, 0, IntPtr.Zero); keybd_event(0x12, 0, 2, IntPtr.Zero);   /* Alt: allows SetForegroundWindow */
        AttachThreadInput(me, fg, true);
        ShowWindow(h, 9);
        SetForegroundWindow(h);
        AttachThreadInput(me, fg, false);
    }
    public static void Key(ushort scan, bool ext) {
        INPUT[] i = new INPUT[2];
        uint e = ext ? 1u : 0u;
        i[0].type = 1; i[0].ki.scan = scan; i[0].ki.flags = 8 | e;
        i[1].type = 1; i[1].ki.scan = scan; i[1].ki.flags = 8 | 2 | e;
        SendInput(1, new INPUT[] { i[0] }, Marshal.SizeOf(typeof(INPUT)));
        System.Threading.Thread.Sleep(80);
        SendInput(1, new INPUT[] { i[1] }, Marshal.SizeOf(typeof(INPUT)));
    }
}
"@
$p = Get-Process -Id $ProcessId
[KS]::Front($p.MainWindowHandle)
Start-Sleep -Milliseconds 300
[KS]::Key([uint16]$Scan, [bool]$Ext)
