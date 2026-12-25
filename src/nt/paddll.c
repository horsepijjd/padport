/* paddll.c - PADPORT.DLL, WINMM joystick driver of PADPORT for Windows NT 3.1 - 4.0.
 *
 * WINMM loads it from [drivers32] joystick=padport.dll and opens it once per joystick. Parallel
 * port pads, the game port and program controlled joysticks are read through PADPORT.SYS
 * (\\.\PADPORT); keyboard keys are read here. Settings: the Parameters key of the PadPort service
 * (see padioctl.h), shared with PADPORT.SYS.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../inc/joydrv.h"
#include "../inc/padioctl.h"
#include "../pad/pad.h"
#include "../inc/padcfg.h"

/* the DLL never touches ports: the hardware readers of the core are not used here */
#define PAD_IN(p)       ((void)(p), (unsigned char)0xFF)
#define PAD_OUT(p, v)   ((void)(p), (void)(v))
#define PAD_DELAY(us)   ((void)(us))
#define PAD_IRQ_OFF(f)  ((f) = 0)
#define PAD_IRQ_ON(f)   ((void)(f))
#include "../pad/pad.c"

static PADCFG g_cfg[PAD_MAXJOY];
static PADCAL g_cal[PAD_MAXJOY];
static unsigned short g_jcal[PAD_MAXJOY][6];
static UINT g_njoy = 2;
static BOOL g_loaded;
static HANDLE g_dev = INVALID_HANDLE_VALUE;
static DWORD g_devtry;

static void load_config(void)
{
    HKEY k = 0;
    char name[16], buf[128];
    DWORD type, n;
    int i;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, PADPORT_PARAMS_KEY, 0, KEY_READ, &k) != ERROR_SUCCESS)
        k = 0;
    g_njoy = 2;
    for (i = 0; i < PAD_MAXJOY; i++) {
        PADCFG *c = &g_cfg[i];
        buf[0] = 0;
        wsprintfA(name, "Joystick%d", i + 1);
        n = sizeof(buf) - 1;
        if (!k || RegQueryValueExA(k, name, 0, &type, (BYTE *)buf, &n) != ERROR_SUCCESS || type != REG_SZ)
            lstrcpyA(buf, i == 0 ? "snes, lpt1, 10" : i == 1 ? "snes, lpt1, 12" : "none");
        buf[sizeof(buf) - 1] = 0;
        if (!pad_parse(c, buf))
            pad_parse(c, "none");
        wsprintfA(name, "Buttons%d", i + 1);
        n = sizeof(buf) - 1;
        if (k && RegQueryValueExA(k, name, 0, &type, (BYTE *)buf, &n) == ERROR_SUCCESS && type == REG_SZ) {
            buf[n < sizeof(buf) ? n : sizeof(buf) - 1] = 0;
            pad_parse_buttons(c, buf);
        }
        wsprintfA(name, "Keys%d", i + 1);
        n = sizeof(buf) - 1;
        if ((c->type == PT_KEYS || c->type == PT_MOUSE) && k &&
            RegQueryValueExA(k, name, 0, &type, (BYTE *)buf, &n) == ERROR_SUCCESS && type == REG_SZ) {
            buf[n < sizeof(buf) ? n : sizeof(buf) - 1] = 0;
            pad_parse_keys(c, buf);
        }
        if (c->type != PT_NONE && (UINT)(i + 1) > g_njoy)
            g_njoy = i + 1;
        g_cal[i].valid = 0;
    }
    if (k)
        RegCloseKey(k);
    g_loaded = TRUE;
}

static HANDLE device(void)
{
    /* after a failure, retry at most every two seconds (the service may start later) */
    if (g_dev == INVALID_HANDLE_VALUE && GetTickCount() - g_devtry > 2000) {
        g_devtry = GetTickCount();
        g_dev = CreateFileA("\\\\.\\PADPORT", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                            OPEN_EXISTING, 0, 0);
    }
    return g_dev;
}

static int key_down(unsigned char vk)
{
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

static BOOL read_joy(UINT id, PADSTATE *s)
{
    PADCFG *c;
    PADRAW r;
    if (!g_loaded)
        load_config();
    c = &g_cfg[id];
    if (c->type == PT_NONE)
        return FALSE;
    if (c->type == PT_KEYS) {
        pad_read_keys(c, key_down, &r);
    } else if (c->type == PT_MOUSE) {
        POINT pt;
        GetCursorPos(&pt);
        pad_read_mouse(c, pt.x, pt.y, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), key_down, &r);
    } else {
        PADRAWIO v;
        ULONG jid = id;
        DWORD got = 0;
        HANDLE h = device();
        if (h == INVALID_HANDLE_VALUE ||
            !DeviceIoControl(h, IOCTL_PADPORT_READ, &jid, sizeof(jid), &v, sizeof(v), &got, 0) || got < sizeof(v))
            return FALSE;
        r.bits = v.bits;
        r.ax[0] = v.ax[0];
        r.ax[1] = v.ax[1];
        r.ax[2] = v.ax[2];
        r.ax[3] = v.ax[3];
        r.flags = v.flags;
        r.id = v.id;
    }
    pad_to_state(c, &r, &g_cal[id], s);
    return s->present;
}

static void put_name(void *dst, int wide, const char *s, int max)
{
    int i;
    for (i = 0; i < max - 1 && s[i]; i++) {
        if (wide)
            ((WCHAR *)dst)[i] = (unsigned char)s[i];
        else
            ((char *)dst)[i] = s[i];
    }
    if (wide)
        ((WCHAR *)dst)[i] = 0;
    else
        ((char *)dst)[i] = 0;
}

/* JOYCAPSW (NT, UINT fields): wMid, wPid, szPname[32] WCHAR, 9 UINT; Windows 95 / NT 4.0 part:
   10 UINT, szRegKey[32], szOEMVxD[260]. JOYCAPSA: the same with char strings. The size tells. */
static DWORD get_caps(UINT id, BYTE *p, UINT size)
{
    BYTE caps[728];
    char name[48];
    PADCFG *c = &g_cfg[id];
    int wide = !(size == 72 || size == 404), cs = wide ? 2 : 1;
    UINT *u;
    UINT i;
    if (!g_loaded)
        load_config();
    for (i = 0; i < sizeof(caps); i++)
        caps[i] = 0;
    *(WORD *)caps = VJ_MID;
    *(WORD *)(caps + 2) = VJ_PID;
    lstrcpyA(name, "PadPort ");
    pad_describe(c, name + 8, sizeof(name) - 8);
    put_name(caps + 4, wide, name, 32);
    u = (UINT *)(caps + 4 + 32 * cs);
    u[1] = u[3] = 65535;                       /* X, Y max */
    u[6] = c->nbtn;
    u[7] = 10;
    u[8] = 1000;
    u[15] = 0;                                  /* wCaps */
    u[16] = 4;                                  /* wMaxAxes */
    u[17] = 2;                                  /* wNumAxes */
    u[18] = PAD_MAXBTN;                         /* wMaxButtons */
    if (c->type == PT_PSX || c->type == PT_API || (c->type == PT_GAMEPORT && c->pin == 2)) {
        u[5] = 65535;                           /* Z max */
        u[10] = 65535;                          /* R max */
        u[15] = JOYCAPS_HASZ | JOYCAPS_HASR;
        u[17] = 4;
    }
    put_name((BYTE *)(u + 19), wide, "PadPort", 32);
    i = 4 + 32 * cs + 19 * 4 + 32 * cs + 260 * cs;
    if (size > i)
        size = i;
    for (i = 0; i < size; i++)
        p[i] = caps[i];
    return 0;
}

/* PadSetState: sets a joystick configured as "api" (id 0-based) for all programs */
BOOL WINAPI PadSetState(UINT id, const PADFEED *f)
{
    PADSET_FEED s;
    DWORD got;
    HANDLE h = device();
    if (!f || h == INVALID_HANDLE_VALUE)
        return FALSE;
    s.joystick = id;
    s.x = f->x;
    s.y = f->y;
    s.z = f->z;
    s.r = f->r;
    s.buttons = f->buttons;
    return DeviceIoControl(h, IOCTL_PADPORT_FEED, &s, sizeof(s), 0, 0, &got, 0);
}

/* ---------------------------------------------------------------- settings dialog */

static HINSTANCE g_inst;
static const char *const g_fieldkey[3] = { "Joystick%d", "Buttons%d", "Keys%d" };

int vj_cfg_read(int joy, int field, char *buf, int size)
{
    HKEY k;
    char name[16];
    DWORD type, n = size - 1;
    int ok = 0;
    wsprintfA(name, g_fieldkey[field], joy + 1);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, PADPORT_PARAMS_KEY, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        ok = RegQueryValueExA(k, name, 0, &type, (BYTE *)buf, &n) == ERROR_SUCCESS && type == REG_SZ && n > 1;
        RegCloseKey(k);
    }
    buf[ok ? (n < (DWORD)size ? n : (DWORD)size - 1) : 0] = 0;
    return ok;
}

int vj_cfg_write(int joy, int field, const char *value)
{
    HKEY k;
    DWORD disp;
    char name[16];
    LONG r;
    wsprintfA(name, g_fieldkey[field], joy + 1);
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, PADPORT_PARAMS_KEY, 0, "", 0, KEY_ALL_ACCESS, 0, &k, &disp) != ERROR_SUCCESS)
        return 0;
    if (*value) {
        r = RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)value, lstrlenA(value) + 1);
    } else {
        RegDeleteValueA(k, name);   /* not set: nothing to delete */
        r = ERROR_SUCCESS;
    }
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

void vj_cfg_apply(void)
{
    DWORD got;
    HANDLE h = device();
    if (h != INVALID_HANDLE_VALUE)
        DeviceIoControl(h, IOCTL_PADPORT_RELOAD, 0, 0, 0, 0, &got, 0);
    load_config();
}

int vj_cfg_state(int joy, PADSTATE *s)
{
    return read_joy((UINT)joy, s);
}

const char *vj_cfg_default(int joy)
{
    return joy == 0 ? "snes, lpt1, 10" : joy == 1 ? "snes, lpt1, 12" : "none";
}

/* PadConfig: the settings dialog (Control Panel Drivers "Setup", rundll style callers) */
BOOL WINAPI PadConfig(HWND parent)
{
    if (!g_loaded)
        load_config();
    return vj_config(parent, g_inst);
}

LONG WINAPI DriverProc(DWORD dwId, HANDLE hDrv, UINT msg, LONG p1, LONG p2)
{
    UINT id = (UINT)dwId - 1;
    PADSTATE s;
    (void)hDrv;
    switch (msg) {
    case DRV_LOAD:
    case DRV_ENABLE:
        load_config();
        return 1;
    case DRV_FREE:
    case DRV_DISABLE:
    case DRV_CLOSE:
        return 1;
    case DRV_OPEN:
        if (!g_loaded)
            load_config();
        if ((DWORD)p2 >= PAD_MAXJOY)
            return 0;
        return p2 + 1;
    case DRV_QUERYCONFIGURE:
        return 1;
    case DRV_CONFIGURE:
        PadConfig((HWND)p1);
        return DRVCNF_OK;
    case DRV_INSTALL:
    case DRV_REMOVE:
        return DRVCNF_RESTART;
    case JDD_GETNUMDEVS:
        if (!g_loaded)
            load_config();
        return g_njoy;
    case JDD_GETDEVCAPS:
        if (id >= PAD_MAXJOY || !p1)
            return JOYERR_PARMS;
        return get_caps(id, (BYTE *)p1, (UINT)p2);
    case JDD_GETPOS: {
        UINT *ji = (UINT *)p1;                  /* JOYINFO: 4 UINT */
        if (id >= PAD_MAXJOY || !ji)
            return JOYERR_PARMS;
        if (!read_joy(id, &s))
            return JOYERR_UNPLUGGED;
        ji[0] = s.x;
        ji[1] = s.y;
        ji[2] = s.naxes > 2 ? s.z : 0;
        ji[3] = (UINT)(s.buttons & 0xFFFF);
        return 0;
    }
    case JDD_GETPOSEX: {
        JOYINFOEXX *p = (JOYINFOEXX *)p1;
        unsigned long b;
        if (id >= PAD_MAXJOY || !p || p->dwSize < sizeof(JOYINFOEXX))
            return JOYERR_PARMS;
        if (!read_joy(id, &s))
            return JOYERR_UNPLUGGED;
        p->dwXpos = s.x;
        p->dwYpos = s.y;
        p->dwZpos = s.naxes > 2 ? s.z : 0;
        p->dwRpos = s.naxes > 3 ? s.r : 0;
        p->dwUpos = p->dwVpos = 0;
        p->dwButtons = s.buttons;
        p->dwButtonNumber = 0;
        for (b = s.buttons; b; b >>= 1)
            p->dwButtonNumber += b & 1;
        p->dwPOV = JOY_POVCENTERED;
        return 0;
    }
    case JDD_SETCALIBRATION: {
        /* NT 3.1 passes two JOYCALIBRATE of six WORDs; digital pads ignore them */
        unsigned short *n = (unsigned short *)p1, *o = (unsigned short *)p2;
        int i;
        if (id >= PAD_MAXJOY || !n || !o)
            return JOYERR_PARMS;
        for (i = 0; i < 6; i++) {
            o[i] = g_jcal[id][i];
            g_jcal[id][i] = n[i];
        }
        return 0;
    }
    case JDD_CONFIGCHANGED:
        load_config();
        return 0;
    }
    return 0;
}

BOOL WINAPI DllEntry(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
        g_inst = inst;
    if (reason == DLL_PROCESS_DETACH && g_dev != INVALID_HANDLE_VALUE) {
        CloseHandle(g_dev);
        g_dev = INVALID_HANDLE_VALUE;
    }
    return TRUE;
}
