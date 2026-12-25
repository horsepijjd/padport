/* padport.c - PADPORT.DRV, virtual joystick driver for Windows 3.0 with Multimedia Extensions,
 * Windows 3.1 and Windows 95/98/ME (MMSYSTEM installable joystick driver).
 *
 * Each joystick reads one device: console pads on the parallel port (SNES, NES, Four Score,
 * SNES MultiTap, PlayStation, Genesis, Atari), the analog game port, keyboard keys or a state
 * set by a program (PadSetState). Configuration: [padport.drv] of SYSTEM.INI, see README.md.
 *
 *   [drivers]
 *   joystick=padport.drv
 */
#include <windows.h>
#include "../pad/pad.h"
#include "../inc/joydrv.h"
#include "../inc/padcfg.h"

#define INI     "system.ini"
#define SECTION "padport.drv"

static PADCFG g_cfg[PAD_MAXJOY];
static PADCAL g_cal[PAD_MAXJOY];
static PADRAW g_feed[PAD_MAXJOY];
static JOYCAL16 g_jcal[PAD_MAXJOY];
static WORD g_njoy = 2;
static BOOL g_loaded;

static const char *const g_defaults[2] = { "snes, lpt1, 10", "snes, lpt1, 12" };

/* parallel port base of LPTn from the BIOS data area (0040:0008) */
static WORD lpt_base(int n)
{
    WORD sel = LOWORD((DWORD)GetProcAddress(GetModuleHandle("KERNEL"), "__0040H"));
    if (!sel || n < 1 || n > 3)
        return 0;
    return *(WORD FAR *)MAKELP(sel, 6 + 2 * n);
}

static void load_config(void)
{
    char key[16], buf[128];
    int i;
    g_njoy = 2;
    for (i = 0; i < PAD_MAXJOY; i++) {
        PADCFG *c = &g_cfg[i];
        wsprintf(key, "Joystick%d", i + 1);
        GetPrivateProfileString(SECTION, key, i < 2 ? g_defaults[i] : "none", buf, sizeof(buf), INI);
        if (!pad_parse(c, buf)) {
            OutputDebugString("PADPORT: invalid ");
            OutputDebugString(key);
            OutputDebugString("\r\n");
            pad_parse(c, "none");
        }
        if (c->lpt)
            c->port = lpt_base(c->lpt);
        wsprintf(key, "Buttons%d", i + 1);
        if (GetPrivateProfileString(SECTION, key, "", buf, sizeof(buf), INI) && !pad_parse_buttons(c, buf))
            OutputDebugString("PADPORT: invalid Buttons\r\n");
        wsprintf(key, "Keys%d", i + 1);
        if ((c->type == PT_KEYS || c->type == PT_MOUSE) &&
            GetPrivateProfileString(SECTION, key, "", buf, sizeof(buf), INI) && !pad_parse_keys(c, buf))
            OutputDebugString("PADPORT: invalid Keys\r\n");
        if (c->type != PT_NONE && i + 1 > (int)g_njoy)
            g_njoy = (WORD)(i + 1);
        g_cal[i].valid = 0;
    }
    g_loaded = TRUE;
}

static int key_down(unsigned char vk)
{
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

/* reads joystick id (0-based); returns FALSE if nothing answered */
static BOOL read_joy(WORD id, PADSTATE *s)
{
    PADRAW r;
    PADCFG *c;
    if (!g_loaded)
        load_config();
    c = &g_cfg[id];
    switch (c->type) {
    case PT_NONE:
        return FALSE;
    case PT_KEYS:
        pad_read_keys(c, key_down, &r);
        break;
    case PT_MOUSE: {
        POINT pt;
        GetCursorPos(&pt);
        pad_read_mouse(c, pt.x, pt.y, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), key_down, &r);
        break;
    }
    case PT_API:
        r = g_feed[id];
        break;
    default:
        pad_read(c, &r);
        break;
    }
    pad_to_state(c, &r, &g_cal[id], s);
    return s->present;
}

static void copy_bytes(void FAR *d, const void FAR *s, WORD n)
{
    char FAR *dp = d;
    const char FAR *sp = s;
    while (n--)
        *dp++ = *sp++;
}

static DWORD get_caps(WORD id, JOYCAPS16 FAR *p, WORD size)
{
    JOYCAPS16 jc;
    PADCFG *c = &g_cfg[id];
    char FAR *d = (char FAR *)&jc;
    int i;
    if (!g_loaded)
        load_config();
    for (i = 0; i < (int)sizeof(jc); i++)
        d[i] = 0;
    jc.wMid = VJ_MID;
    jc.wPid = VJ_PID;
    lstrcpy(jc.szPname, "PadPort ");
    pad_describe(c, jc.szPname + 8, sizeof(jc.szPname) - 8);
    jc.wXmax = jc.wYmax = 65535U;
    jc.wPeriodMin = 10;
    jc.wPeriodMax = 1000;
    jc.wNumButtons = c->nbtn;
    jc.wMaxButtons = PAD_MAXBTN;
    jc.wMaxAxes = 4;
    jc.wNumAxes = 2;
    if (c->type == PT_PSX || c->type == PT_API || (c->type == PT_GAMEPORT && c->pin == 2)) {
        jc.wZmax = jc.wRmax = 65535U;
        jc.wCaps = JOYCAPS_HASZ | JOYCAPS_HASR;
        jc.wNumAxes = 4;
    }
    lstrcpy(jc.szRegKey, "PadPort");
    copy_bytes(p, &jc, size < sizeof(jc) ? size : sizeof(jc));
    return 0;
}

static DWORD get_pos(WORD id, JOYINFO16 FAR *p)
{
    PADSTATE s;
    if (!read_joy(id, &s))
        return JOYERR_UNPLUGGED;
    p->wXpos = s.x;
    p->wYpos = s.y;
    p->wZpos = s.naxes > 2 ? s.z : 0;
    p->wButtons = (WORD)s.buttons;
    return 0;
}

static DWORD get_posex(WORD id, JOYINFOEXX FAR *p)
{
    PADSTATE s;
    unsigned long b;
    if (p->dwSize < sizeof(JOYINFOEXX))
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

/* PadSetState: sets the state of a joystick configured as "api" (id 0-based) */
BOOL FAR PASCAL __loadds PadSetState(WORD id, const PADFEED FAR *f)
{
    PADRAW *r;
    if (!g_loaded)
        load_config();
    if (id >= PAD_MAXJOY || g_cfg[id].type != PT_API || !f)
        return FALSE;
    r = &g_feed[id];
    r->ax[0] = f->x;
    r->ax[1] = f->y;
    r->ax[2] = f->z;
    r->ax[3] = f->r;
    r->bits = f->buttons;
    r->flags = PRF_PRESENT;
    return TRUE;
}

static void write_defaults(void)
{
    char buf[8];
    if (GetPrivateProfileString(SECTION, "Joystick1", "", buf, sizeof(buf), INI))
        return;
    WritePrivateProfileString(SECTION, "Joystick1", g_defaults[0], INI);
    WritePrivateProfileString(SECTION, "Joystick2", g_defaults[1], INI);
}

/* ---------------------------------------------------------------- settings dialog */

extern WORD __near G_HINST;     /* libentry.asm */
#pragma aux G_HINST "*"

static const char *const g_fieldkey[3] = { "Joystick%d", "Buttons%d", "Keys%d" };

int vj_cfg_read(int joy, int field, char *buf, int size)
{
    char key[16];
    wsprintf(key, g_fieldkey[field], joy + 1);
    return GetPrivateProfileString(SECTION, key, "", buf, size, INI) != 0;
}

int vj_cfg_write(int joy, int field, const char *value)
{
    char key[16];
    wsprintf(key, g_fieldkey[field], joy + 1);
    return WritePrivateProfileString(SECTION, key, *value ? value : NULL, INI) != 0;
}

void vj_cfg_apply(void)
{
    load_config();
}

int vj_cfg_state(int joy, PADSTATE *s)
{
    return read_joy((WORD)joy, s);
}

const char *vj_cfg_default(int joy)
{
    return joy < 2 ? g_defaults[joy] : "none";
}

/* PadConfig: shows the settings dialog (Control Panel Drivers "Setup", PadMap) */
BOOL FAR PASCAL __loadds PadConfig(HWND parent)
{
    if (!g_loaded)
        load_config();
    return vj_config(parent, (HINSTANCE)G_HINST);
}

LRESULT FAR PASCAL __loadds DriverProc(DWORD dwId, HANDLE hDrv, WORD msg, LPARAM p1, LPARAM p2)
{
    WORD id = (WORD)(LOWORD(dwId) - 1);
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
        /* p2 = joystick (0 = JOYSTICKID1); the id becomes dwId of the following messages */
        if (!g_loaded)
            load_config();
        if ((DWORD)p2 >= PAD_MAXJOY)
            return 0;
        return p2 + 1;
    case DRV_QUERYCONFIGURE:
        return 1;
    case DRV_CONFIGURE:
        /* p1 = parent window; the settings apply at once */
        PadConfig((HWND)LOWORD(p1));
        return DRVCNF_OK;
    case DRV_INSTALL:
        write_defaults();
        return DRVCNF_RESTART;
    case DRV_REMOVE:
        return DRVCNF_RESTART;
    case JDD_GETNUMDEVS:
        if (!g_loaded)
            load_config();
        return g_njoy;
    case JDD_GETDEVCAPS:
        if (id >= PAD_MAXJOY || !p1)
            return JOYERR_PARMS;
        return get_caps(id, (JOYCAPS16 FAR *)p1, (WORD)p2);
    case JDD_GETPOS:
        if (id >= PAD_MAXJOY || !p1)
            return JOYERR_PARMS;
        return get_pos(id, (JOYINFO16 FAR *)p1);
    case JDD_GETPOSEX:
        if (id >= PAD_MAXJOY || !p1)
            return JOYERR_PARMS;
        return get_posex(id, (JOYINFOEXX FAR *)p1);
    case JDD_SETCALIBRATION:
        /* digital pads and the self-calibrating game port ignore it; keep the values */
        if (id >= PAD_MAXJOY || !p1 || !p2)
            return JOYERR_PARMS;
        copy_bytes((void FAR *)p2, &g_jcal[id], sizeof(JOYCAL16));
        copy_bytes(&g_jcal[id], (void FAR *)p1, sizeof(JOYCAL16));
        return 0;
    case JDD_CONFIGCHANGED:
        load_config();
        return 0;
    }
    return 0;
}
