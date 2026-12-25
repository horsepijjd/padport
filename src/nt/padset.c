/* padset.c - PADSET.EXE, installer and test tool of PADPORT for Windows NT 3.1 - 4.0
 *
 *   padset install            copies PADPORT.SYS and PADPORT.DLL, creates and starts the PadPort service,
 *                              sets [drivers32] joystick=padport.dll (administrator)
 *   padset remove             stops and deletes the service, removes joystick=padport.dll
 *   padset set N DEVICE       Joystick N ("snes, lpt1, 10"), applied at once
 *   padset buttons N LIST     button order of joystick N ("b, a, y, x")
 *   padset keys N LIST        keys of a "keys" joystick (up, down, left, right, buttons)
 *   padset show               settings and state of the joysticks (through WINMM)
 *   padset test [N]           shows the state of the joysticks until a key is pressed
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdarg.h>
#include <mmsystem.h>
#include "../inc/padioctl.h"

/* the core validates settings here; it never touches ports in this program */
#define PAD_IN(p)       ((void)(p), (unsigned char)0xFF)
#define PAD_OUT(p, v)   ((void)(p), (void)(v))
#define PAD_DELAY(us)   ((void)(us))
#define PAD_IRQ_OFF(f)  ((f) = 0)
#define PAD_IRQ_ON(f)   ((void)(f))
#include "../pad/pad.c"

#define SERVICE  "PadPort"
#define DRV32KEY "Software\\Microsoft\\Windows NT\\CurrentVersion\\Drivers32"

static HANDLE g_out;

static void out(const char *s)
{
    DWORD n;
    WriteFile(g_out, s, lstrlenA(s), &n, 0);
}

static void outf(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    wvsprintfA(buf, fmt, ap);
    va_end(ap);
    out(buf);
}

static void err(const char *what)
{
    char msg[256];
    DWORD e = GetLastError();
    if (!FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM, 0, e, 0, msg, sizeof(msg), 0))
        wsprintfA(msg, "error %lu\r\n", e);
    outf("%s: %s", what, msg);
}

static BOOL copy_to(const char *dir, const char *name, const char *srcdir)
{
    char src[MAX_PATH], dst[MAX_PATH];
    wsprintfA(src, "%s\\%s", srcdir, name);
    wsprintfA(dst, "%s\\%s", dir, name);
    if (!CopyFileA(src, dst, FALSE)) {
        err(src);
        return FALSE;
    }
    outf("copied %s\r\n", dst);
    return TRUE;
}

static void reload(void)
{
    DWORD got;
    HANDLE h = CreateFileA("\\\\.\\PADPORT", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                           OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DeviceIoControl(h, IOCTL_PADPORT_RELOAD, 0, 0, 0, 0, &got, 0);
    CloseHandle(h);
}

static BOOL set_param(const char *name, const char *value)
{
    HKEY k;
    DWORD disp;
    LONG r = RegCreateKeyExA(HKEY_LOCAL_MACHINE, PADPORT_PARAMS_KEY, 0, "", 0, KEY_ALL_ACCESS, 0, &k, &disp);
    if (r != ERROR_SUCCESS) {
        SetLastError(r);
        err(PADPORT_PARAMS_KEY);
        return FALSE;
    }
    r = RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)value, lstrlenA(value) + 1);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS) {
        SetLastError(r);
        err(name);
        return FALSE;
    }
    reload();
    return TRUE;
}

static BOOL param_exists(const char *name)
{
    HKEY k;
    DWORD type, n = 0;
    BOOL ok = FALSE;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, PADPORT_PARAMS_KEY, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        ok = RegQueryValueExA(k, name, 0, &type, 0, &n) == ERROR_SUCCESS;
        RegCloseKey(k);
    }
    return ok;
}

static void set_drivers32(BOOL on)
{
    char cur[64];
    HKEY k;
    GetPrivateProfileStringA("drivers32", "joystick", "", cur, sizeof(cur), "system.ini");
    if (on) {
        if (cur[0] && lstrcmpiA(cur, "padport.dll"))
            outf("replacing joystick=%s\r\n", cur);
        WritePrivateProfileStringA("drivers32", "joystick", "padport.dll", "system.ini");
    } else if (!lstrcmpiA(cur, "padport.dll")) {
        WritePrivateProfileStringA("drivers32", "joystick", 0, "system.ini");
    }
    /* NT 4.0 keeps [drivers32] in the registry; NT 3.1 may map it there too */
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, DRV32KEY, 0, KEY_ALL_ACCESS, &k) == ERROR_SUCCESS) {
        DWORD type, n = sizeof(cur);
        if (on)
            RegSetValueExA(k, "joystick", 0, REG_SZ, (const BYTE *)"padport.dll", sizeof("padport.dll"));
        else if (RegQueryValueExA(k, "joystick", 0, &type, (BYTE *)cur, &n) == ERROR_SUCCESS && !lstrcmpiA(cur, "padport.dll"))
            RegDeleteValueA(k, "joystick");
        RegCloseKey(k);
    }
    outf(on ? "joystick=padport.dll set in [drivers32]\r\n" : "joystick driver entry removed\r\n");
}

static int install(void)
{
    char sys[MAX_PATH], drv[MAX_PATH], me[MAX_PATH], *p;
    SC_HANDLE scm, svc;
    int ok = 1;

    GetModuleFileNameA(0, me, sizeof(me));
    for (p = me + lstrlenA(me); p > me && p[-1] != '\\'; p--)
        ;
    if (p > me)
        p[-1] = 0;
    GetSystemDirectoryA(sys, sizeof(sys));
    wsprintfA(drv, "%s\\drivers", sys);
    if (!copy_to(drv, "PADPORT.SYS", me) || !copy_to(sys, "PADPORT.DLL", me))
        return 1;
    scm = OpenSCManagerA(0, 0, SC_MANAGER_ALL_ACCESS);
    if (!scm) {
        err("OpenSCManager");
        return 1;
    }
    svc = CreateServiceA(scm, SERVICE, "PadPort joystick driver", SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER,
                         SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, "\\SystemRoot\\System32\\drivers\\padport.sys",
                         0, 0, 0, 0, 0);
    if (!svc && GetLastError() == ERROR_SERVICE_EXISTS)
        svc = OpenServiceA(scm, SERVICE, SERVICE_ALL_ACCESS);
    if (!svc) {
        err("CreateService");
        CloseServiceHandle(scm);
        return 1;
    }
    if (!param_exists("Joystick1"))
        set_param("Joystick1", "snes, lpt1, 10");
    if (!param_exists("Joystick2"))
        set_param("Joystick2", "snes, lpt1, 12");
    if (!StartServiceA(svc, 0, 0) && GetLastError() != ERROR_SERVICE_ALREADY_RUNNING) {
        err("StartService");
        ok = 0;
    } else {
        out("PadPort service started\r\n");
    }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    set_drivers32(TRUE);
    out(ok ? "installed; programs started from now on see the joysticks\r\n"
           : "installed; restart Windows NT to start the driver\r\n");
    return ok ? 0 : 1;
}

static int remove_all(void)
{
    SC_HANDLE scm, svc;
    SERVICE_STATUS st;
    set_drivers32(FALSE);
    scm = OpenSCManagerA(0, 0, SC_MANAGER_ALL_ACCESS);
    if (!scm) {
        err("OpenSCManager");
        return 1;
    }
    svc = OpenServiceA(scm, SERVICE, SERVICE_ALL_ACCESS);
    if (svc) {
        ControlService(svc, SERVICE_CONTROL_STOP, &st);
        if (DeleteService(svc))
            out("PadPort service deleted (PADPORT.SYS and PADPORT.DLL stay in the system directory)\r\n");
        else
            err("DeleteService");
        CloseServiceHandle(svc);
    } else {
        out("PadPort service not installed\r\n");
    }
    CloseServiceHandle(scm);
    return 0;
}

static int show(int loop, int only)
{
    UINT n = joyGetNumDevs(), i;
    JOYCAPSA jc;
    JOYINFO ji;
    if (!n) {
        out("no joystick driver (joyGetNumDevs = 0)\r\n");
        return 1;
    }
    if (!loop) {
        outf("joyGetNumDevs = %u\r\n", n);
        for (i = 0; i < n && i < 16; i++) {
            UINT r = joyGetDevCapsA(i, &jc, sizeof(jc));
            if (r)
                outf("%u: joyGetDevCaps error %u\r\n", i + 1, r);
            else
                outf("%u: %s, %u buttons\r\n", i + 1, jc.szPname, jc.wNumButtons);
        }
    }
    do {
        for (i = 0; i < n && i < 16; i++) {
            UINT r;
            if (only && i + 1 != (UINT)only)
                continue;
            r = joyGetPos(i, &ji);
            if (r)
                outf("%u: %s   ", i + 1, r == JOYERR_UNPLUGGED ? "unplugged" : "error");
            else
                outf("%u: x %5u y %5u z %5u b %04x   ", i + 1, ji.wXpos, ji.wYpos, ji.wZpos, ji.wButtons);
        }
        out(loop ? "\r" : "\r\n");
        if (loop) {
            HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
            if (WaitForSingleObject(in, 50) == WAIT_OBJECT_0) {
                INPUT_RECORD ir;
                DWORD got;
                ReadConsoleInputA(in, &ir, 1, &got);
                if (got && ir.EventType == KEY_EVENT && ir.Event.KeyEvent.bKeyDown)
                    break;
            }
        }
    } while (loop);
    out("\r\n");
    return 0;
}

static int num(const char *s)
{
    int v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + *s++ - '0';
    return *s ? 0 : v;
}

/* the rest of the command line after n words */
static const char *args_from(const char *cmd, int n)
{
    int q = 0;
    while (*cmd == ' ' || *cmd == '\t')
        cmd++;
    while (n--) {
        while (*cmd && (q || (*cmd != ' ' && *cmd != '\t'))) {
            if (*cmd == '"')
                q = !q;
            cmd++;
        }
        while (*cmd == ' ' || *cmd == '\t')
            cmd++;
    }
    return cmd;
}

static void word(const char *cmd, int n, char *w, int size)
{
    const char *p = args_from(cmd, n);
    int i = 0;
    while (*p && *p != ' ' && *p != '\t' && i < size - 1)
        w[i++] = *p++;
    w[i] = 0;
}

static int usage(void)
{
    out("PADSET 1.0 - PadPort joystick driver for Windows NT\r\n\r\n"
        "  padset install          install and start the driver (administrator)\r\n"
        "  padset remove           remove the driver\r\n"
        "  padset set N DEVICE     joystick N: snes|nes|fourscore|snesmt|psx|genesis|atari [, lptN|port]\r\n"
        "                           [, pin] [, pad], gameport [a|b|ab], keys, mouse, api, none\r\n"
        "  padset buttons N LIST   button order, e.g. b, a, y, x, l, r, select, start\r\n"
        "  padset keys N LIST      keys joystick: up, down, left, right, button keys\r\n"
        "                           mouse joystick: button keys (lbutton, rbutton, ...)\r\n"
        "  padset config           settings dialog\r\n"
        "  padset show             joysticks as WINMM reports them\r\n"
        "  padset test [N]         live state until a key is pressed\r\n");
    return 2;
}

void __cdecl mainCRTStartup(void)
{
    const char *cmd = GetCommandLineA();
    char w[16], name[16];
    int rc, n;
    g_out = GetStdHandle(STD_OUTPUT_HANDLE);
    word(cmd, 1, w, sizeof(w));
    if (!lstrcmpiA(w, "install")) {
        rc = install();
    } else if (!lstrcmpiA(w, "remove")) {
        rc = remove_all();
    } else if (!lstrcmpiA(w, "show")) {
        rc = show(0, 0);
    } else if (!lstrcmpiA(w, "diag")) {
        /* how WINMM would load the driver */
        char val[128];
        HINSTANCE h;
        HANDLE drv;
        WCHAR wval[128];
        GetPrivateProfileStringA("drivers32", "joystick", "(none)", val, sizeof(val), "system.ini");
        outf("[drivers32] joystick=%s\r\n", val);
        GetPrivateProfileStringW(L"Drivers32", L"joystick", L"(none)", wval, 128, L"system.ini");
        WideCharToMultiByte(CP_ACP, 0, wval, -1, val, sizeof(val), 0, 0);
        outf("Unicode lookup: %s\r\n", val);
        h = LoadLibraryA("padport.dll");
        if (!h)
            err("LoadLibrary padport.dll");
        else
            outf("padport.dll loaded at %08lX, DriverProc %08lX\r\n", (DWORD)h, (DWORD)GetProcAddress(h, "DriverProc"));
        drv = OpenDriver(L"joystick", NULL, 0);
        outf("OpenDriver(joystick) = %08lX\r\n", (DWORD)drv);
        if (drv) {
            outf("JDD_GETNUMDEVS = %ld\r\n", SendDriverMessage(drv, 0x801, 0, 0));
            CloseDriver(drv, 0, 0);
        } else {
            err("OpenDriver");
        }
        {
            HANDLE d = CreateFileA("\\\\.\\PADPORT", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                                   OPEN_EXISTING, 0, 0);
            if (d == INVALID_HANDLE_VALUE)
                err("\\\\.\\PADPORT");
            else {
                out("\\\\.\\PADPORT opened\r\n");
                CloseHandle(d);
            }
        }
        rc = 0;
    } else if (!lstrcmpiA(w, "config")) {
        HINSTANCE h = LoadLibraryA("padport.dll");
        BOOL (WINAPI *cfg)(HWND) = h ? (BOOL (WINAPI *)(HWND))GetProcAddress(h, "PadConfig") : 0;
        if (!cfg) {
            err("padport.dll");
            rc = 1;
        } else {
            rc = cfg(0) ? 0 : 1;
        }
    } else if (!lstrcmpiA(w, "test")) {
        word(cmd, 2, name, sizeof(name));
        rc = show(1, num(name));
    } else if (!lstrcmpiA(w, "set") || !lstrcmpiA(w, "buttons") || !lstrcmpiA(w, "keys")) {
        const char *v;
        word(cmd, 2, name, sizeof(name));
        n = num(name);
        v = args_from(cmd, 3);
        if (n < 1 || n > 16 || !*v) {
            rc = usage();
        } else {
            char val[128];
            int i = 0;
            for (; *v && i < (int)sizeof(val) - 1; v++)
                if (*v != '"')
                    val[i++] = *v;
            val[i] = 0;
            {
                PADCFG c;
                int good;
                if (!lstrcmpiA(w, "set")) {
                    good = pad_parse(&c, val);
                } else if (!lstrcmpiA(w, "keys")) {
                    /* keys of a keyboard joystick (4 directions + buttons) or buttons of a mouse joystick */
                    pad_parse(&c, "keys");
                    good = pad_parse_keys(&c, val);
                    if (!good) {
                        pad_parse(&c, "mouse");
                        good = pad_parse_keys(&c, val);
                    }
                } else {
                    pad_parse(&c, "api");
                    good = pad_parse_buttons(&c, val);
                }
                if (!good) {
                    outf("invalid: %s\r\n", val);
                    ExitProcess(1);
                }
            }
            wsprintfA(name, "%s%d", (LPSTR)(!lstrcmpiA(w, "set") ? "Joystick" : !lstrcmpiA(w, "keys") ? "Keys" : "Buttons"), n);
            rc = set_param(name, val) ? 0 : 1;
            if (!rc)
                outf("%s = %s\r\n", name, val);
        }
    } else {
        rc = usage();
    }
    ExitProcess(rc);
}
