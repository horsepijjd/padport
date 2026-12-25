/* joytest.c - JOYTEST.EXE, automatic test of PADPORT.DRV and PADMAP.EXE in an emulated
 * Windows 3.x (tests/emu). Writes C:\TEST\JOYTEST.LOG and exits Windows.
 *
 *   joytest mm      MMSYSTEM: joyGetNumDevs / joyGetDevCaps / joyGetPos of joystick 1 ("api",
 *                   set with PadSetState) and 2 (parallel port pad of LPTPAD: B + Start held);
 *                   then PADMAP (MMSYSTEM source) must turn button 1 of joystick 1 into the
 *                   key A for this window
 *   joytest direct  PADMAP reading the parallel port itself (Windows 3.0 without MMSYSTEM,
 *                   real mode): LPTPAD holds B on pin 10, PADMAP must send the key A
 */
#include <windows.h>
#include "../../src/inc/joydrv.h"

#define LOG "C:\\TEST\\JOYTEST.LOG"

static HFILE g_log = HFILE_ERROR;
static int g_fail, g_pass;
static HWND g_wnd;
static int g_keydown, g_keyup;

static void logs(const char *s)
{
    if (g_log != HFILE_ERROR)
        _lwrite(g_log, s, lstrlen(s));
}

static void check(BOOL ok, const char *what, long v)
{
    char buf[160];
    wsprintf(buf, "%s %s (%ld)\r\n", (LPSTR)(ok ? "PASS" : "FAIL"), (LPSTR)what, v);
    logs(buf);
    if (ok) g_pass++; else g_fail++;
}

/* runs the message loop for ms milliseconds */
static void pump(DWORD ms)
{
    DWORD end = GetTickCount() + ms;
    MSG msg;
    while (GetTickCount() < end) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
}

LRESULT FAR PASCAL __export TestWndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    char buf[64];
    switch (msg) {
    case WM_KEYDOWN:
    case WM_KEYUP:
        wsprintf(buf, "  %s vk %02X lParam %08lX\r\n", (LPSTR)(msg == WM_KEYDOWN ? "WM_KEYDOWN" : "WM_KEYUP"), wp, lp);
        logs(buf);
        if (wp == 'A') {
            if (msg == WM_KEYDOWN) g_keydown++; else g_keyup++;
        }
        return 0;
    }
    return DefWindowProc(w, msg, wp, lp);
}

typedef UINT (FAR PASCAL *JOYNUMPROC)(void);
typedef UINT (FAR PASCAL *JOYPOSPROC)(UINT, JOYINFO16 FAR *);
typedef UINT (FAR PASCAL *JOYCAPSPROC)(UINT, JOYCAPS16 FAR *, UINT);
typedef BOOL (FAR PASCAL *SETSTATEPROC)(WORD, const PADFEED FAR *);

static void write_map_ini(const char *source, const char *device)
{
    WritePrivateProfileString("PadMap", "Source", source, "padmap.ini");
    WritePrivateProfileString("PadMap", "Enabled", "1", "padmap.ini");
    WritePrivateProfileString("PadMap", "RepeatDelay", "0", "padmap.ini");
    WritePrivateProfileString("Joystick1", "Mode", "keys", "padmap.ini");
    WritePrivateProfileString("Joystick1", "Joystick", "1", "padmap.ini");
    WritePrivateProfileString("Joystick1", "Device", device, "padmap.ini");
    WritePrivateProfileString("Joystick1", "Button1", "a", "padmap.ini");
    WritePrivateProfileString("Joystick2", "Mode", "off", "padmap.ini");
}

static HWND start_padmap(void)
{
    HWND m;
    WinExec("padmap.exe", SW_SHOWMINNOACTIVE);
    pump(1500);
    m = FindWindow("PadMap", NULL);
    check(m != NULL, "PADMAP started", (long)(UINT)m);
    SetActiveWindow(g_wnd);
    SetFocus(g_wnd);
    pump(300);
    return m;
}

static void test_mm(void)
{
    HINSTANCE mm, vj;
    JOYNUMPROC num;
    JOYPOSPROC pos;
    JOYCAPSPROC caps;
    SETSTATEPROC set;
    JOYCAPS16 jc;
    JOYINFO16 ji;
    PADFEED f;
    UINT r;
    char buf[100];
    HWND m;

    mm = LoadLibrary("MMSYSTEM.DLL");
    check((UINT)mm >= 32, "MMSYSTEM loaded", (UINT)mm);
    if ((UINT)mm < 32)
        return;
    num = (JOYNUMPROC)GetProcAddress(mm, "JOYGETNUMDEVS");
    pos = (JOYPOSPROC)GetProcAddress(mm, "JOYGETPOS");
    caps = (JOYCAPSPROC)GetProcAddress(mm, "JOYGETDEVCAPS");
    r = num();
    check(r >= 2, "joyGetNumDevs", r);
    r = caps(0, &jc, 54);
    jc.szPname[31] = 0;
    wsprintf(buf, "  caps 1: %s, %u buttons\r\n", (LPSTR)jc.szPname, jc.wNumButtons);
    logs(buf);
    check(r == 0 && jc.wNumButtons == 16 && jc.wXmax == 65535U, "joyGetDevCaps 1 (api)", r);
    r = caps(1, &jc, 54);
    jc.szPname[31] = 0;
    wsprintf(buf, "  caps 2: %s, %u buttons\r\n", (LPSTR)jc.szPname, jc.wNumButtons);
    logs(buf);
    check(r == 0 && jc.wNumButtons == 8, "joyGetDevCaps 2 (snes)", r);

    vj = GetModuleHandle("PADPORT");
    check(vj != NULL, "PADPORT.DRV loaded by MMSYSTEM", (UINT)vj);
    set = vj ? (SETSTATEPROC)GetProcAddress(vj, "PADSETSTATE") : NULL;
    check(set != NULL, "PadSetState found", 0);
    if (!set)
        return;
    r = pos(0, &ji);
    check(r == JOYERR_UNPLUGGED, "joystick 1 unplugged before PadSetState", r);
    f.x = 1000; f.y = 60000U; f.z = 30000; f.r = 0; f.buttons = 0x05;
    check(set(0, &f), "PadSetState", 0);
    r = pos(0, &ji);
    wsprintf(buf, "  joystick 1: r %u x %u y %u z %u b %04X\r\n", r, ji.wXpos, ji.wYpos, ji.wZpos, ji.wButtons);
    logs(buf);
    check(r == 0 && ji.wXpos == 1000 && ji.wYpos == 60000U && ji.wZpos == 30000 && ji.wButtons == 5, "joyGetPos 1", r);
    r = pos(1, &ji);
    wsprintf(buf, "  joystick 2: r %u x %u y %u b %04X\r\n", r, ji.wXpos, ji.wYpos, ji.wButtons);
    logs(buf);
    check(r == 0 && ji.wButtons == 0x81, "joyGetPos 2 (LPT SNES: B + Start)", ji.wButtons);
    check(pos(5, &ji) != 0, "joyGetPos 6 fails", 0);

    /* PADMAP through MMSYSTEM: joystick 1 button 1 -> key A */
    f.x = f.y = 32767; f.buttons = 0;
    set(0, &f);
    write_map_ini("mmsystem", "none");
    m = start_padmap();
    f.buttons = 1;
    set(0, &f);
    pump(1500);
    f.buttons = 0;
    set(0, &f);
    pump(1500);
    check(g_keydown >= 1 && g_keyup >= 1, "PADMAP: button 1 -> A down and up", g_keydown * 10 + g_keyup);
    if (m)
        PostMessage(m, WM_CLOSE, 0, 0);
    pump(500);
    FreeLibrary(mm);
}

static void test_direct(void)
{
    HWND m;
    write_map_ini("direct", "snes, lpt1, 10, delay=3000, sync");
    m = start_padmap();
    /* LPTPAD holds B (button 1) on pin 10 */
    pump(4000);
    check(g_keydown >= 1, "PADMAP direct: LPT SNES B -> A down", g_keydown);
    if (m)
        PostMessage(m, WM_CLOSE, 0, 0);
    pump(1000);
    check(g_keyup >= 1, "PADMAP direct: A up when closed", g_keyup);
}

int PASCAL WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    WNDCLASS wc;
    OFSTRUCT of;
    char buf[80];
    DWORD v = GetVersion();
    (void)prev;
    g_log = OpenFile(LOG, &of, OF_CREATE | OF_WRITE);
    wsprintf(buf, "JOYTEST %s: Windows %u.%02u, flags %04lX\r\n", cmd, LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)),
             GetWinFlags());
    logs(buf);
    wc.style = 0;
    wc.lpfnWndProc = TestWndProc;
    wc.cbClsExtra = wc.cbWndExtra = 0;
    wc.hInstance = inst;
    wc.hIcon = NULL;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "JoyTest";
    RegisterClass(&wc);
    g_wnd = CreateWindow("JoyTest", "JoyTest", WS_OVERLAPPEDWINDOW, 0, 0, 200, 100, NULL, NULL, inst, NULL);
    ShowWindow(g_wnd, show);
    UpdateWindow(g_wnd);
    SetFocus(g_wnd);
    pump(500);
    if (!lstrcmpi(cmd, "direct"))
        test_direct();
    else if (!lstrcmpi(cmd, "cfg")) {
        /* the settings dialog of PADPORT.DRV, for screenshots (stays open) */
        HINSTANCE h = LoadLibrary("PADPORT.DRV");
        BOOL (FAR PASCAL *cfg)(HWND) = (UINT)h >= 32 ? (BOOL (FAR PASCAL *)(HWND))GetProcAddress(h, "PADCONFIG") : NULL;
        check(cfg != NULL, "PadConfig found", (UINT)h);
        if (cfg)
            cfg(g_wnd);
    } else if (!lstrcmpi(cmd, "map")) {
        /* PADMAP and its mapping dialog, for screenshots (stays open) */
        HWND m;
        write_map_ini("mmsystem", "none");
        WinExec("padmap.exe", SW_SHOWNORMAL);
        pump(2000);
        m = FindWindow("PadMap", NULL);
        check(m != NULL, "PADMAP started", (long)(UINT)m);
        _lclose(g_log);
        g_log = HFILE_ERROR;
        if (m)
            PostMessage(m, WM_COMMAND, 133, 0);   /* IDM_MAPPING */
        for (;;)
            pump(1000);
    } else
        test_mm();
    wsprintf(buf, "RESULT %d passed, %d failed\r\n", g_pass, g_fail);
    logs(buf);
    _lclose(g_log);
    ExitWindows(0, 0);
    return 0;
}
