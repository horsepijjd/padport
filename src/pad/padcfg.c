/* padcfg.c - settings dialog of PADPORT: device of each joystick, button order (remapping) and
 * keys of keyboard and mouse joysticks, with the live state of the joystick. The same source
 * builds for Win16 (PADPORT.DRV) and Win32 (PADPORT.DLL on NT); the driver stores the settings. */
#include <windows.h>
#include "pad.h"
#include "../inc/padcfg.h"

#if defined(__NT__) || defined(_WIN32)
#define CMD_ID(wp, lp)    LOWORD(wp)
#define CMD_CODE(wp, lp)  HIWORD(wp)
#define DLGPROC_DECL      BOOL CALLBACK
#else
#define CMD_ID(wp, lp)    (wp)
#define CMD_CODE(wp, lp)  HIWORD(lp)
#define DLGPROC_DECL      BOOL FAR PASCAL __loadds
#endif

#define FIELD 96

static char g_ed[PAD_MAXJOY][3][FIELD];
static int g_cur;

static const char *const g_presets[] = {
    "snes, lpt1, 10", "snes, lpt1, 12", "snes, lpt1, 13", "snes, lpt1, 15", "snes, lpt1, 11",
    "nes, lpt1, 10", "nes, lpt1, 12", "fourscore, lpt1, 10, 1", "fourscore, lpt1, 12, 1",
    "snesmt, lpt1, 10, 1", "snesmt, lpt1, 12, 2", "psx, lpt1, 10", "psx, lpt1, 13",
    "genesis, lpt1", "atari, lpt1", "gameport, a", "gameport, b", "gameport, ab",
    "keys", "mouse", "api", "none", 0
};

/* checks one joystick; on success describes it in msg */
static int validate(int joy, char *msg, int size)
{
    PADCFG c;
    const char *what = 0;
    if (!pad_parse(&c, g_ed[joy][CFG_DEVICE]))
        what = "device";
    else if (g_ed[joy][CFG_BUTTONS][0] && !pad_parse_buttons(&c, g_ed[joy][CFG_BUTTONS]))
        what = "button order";
    else if (g_ed[joy][CFG_KEYS][0] && (c.type == PT_KEYS || c.type == PT_MOUSE) &&
             !pad_parse_keys(&c, g_ed[joy][CFG_KEYS]))
        what = c.type == PT_MOUSE ? "buttons of the mouse" : "keys";
    if (what) {
        wsprintf(msg, "Invalid %s", (LPSTR)what);
        return 0;
    }
    pad_describe(&c, msg, size);
    return 1;
}

static void show(HWND dlg)
{
    SetDlgItemText(dlg, IDC_DEV, g_ed[g_cur][CFG_DEVICE]);
    SetDlgItemText(dlg, IDC_BTN, g_ed[g_cur][CFG_BUTTONS]);
    SetDlgItemText(dlg, IDC_KEYS, g_ed[g_cur][CFG_KEYS]);
}

static void fetch(HWND dlg)
{
    GetDlgItemText(dlg, IDC_DEV, g_ed[g_cur][CFG_DEVICE], FIELD);
    GetDlgItemText(dlg, IDC_BTN, g_ed[g_cur][CFG_BUTTONS], FIELD);
    GetDlgItemText(dlg, IDC_KEYS, g_ed[g_cur][CFG_KEYS], FIELD);
}

static void update_desc(HWND dlg)
{
    char msg[80];
    fetch(dlg);
    validate(g_cur, msg, sizeof(msg));
    SetDlgItemText(dlg, IDC_DESC, msg);
}

static int save(HWND dlg)
{
    char msg[80];
    int i, f;
    fetch(dlg);
    for (i = 0; i < PAD_MAXJOY; i++) {
        if (!validate(i, msg, sizeof(msg))) {
            char t[100];
            wsprintf(t, "Joystick %d: %s", i + 1, (LPSTR)msg);
            MessageBox(dlg, t, "PadPort settings", MB_OK | MB_ICONEXCLAMATION);
            return 0;
        }
    }
    for (i = 0; i < PAD_MAXJOY; i++)
        for (f = 0; f < 3; f++)
            if (!vj_cfg_write(i, f, g_ed[i][f])) {
                MessageBox(dlg, "Could not save (Windows NT: administrators only).",
                           "PadPort settings", MB_OK | MB_ICONEXCLAMATION);
                return 0;
            }
    vj_cfg_apply();
    return 1;
}

static void show_state(HWND dlg)
{
    PADSTATE s;
    char buf[96];
    int n, i;
    if (!vj_cfg_state(g_cur, &s)) {
        SetDlgItemText(dlg, IDC_STATE, "Not connected");
        return;
    }
    /* two short lines: fits 320 pixels */
    n = wsprintf(buf, "X%u Y%u Z%u R%u\nButtons:", s.x, s.y, s.z, s.r);
    for (i = 0; i < PAD_MAXBTN; i++)
        if (s.buttons & (1UL << i))
            n += wsprintf(buf + n, " %d", i + 1);
    SetDlgItemText(dlg, IDC_STATE, buf);
}

static const char g_help[] =
    "Dev: snes, nes, fourscore, snesmt, psx, genesis, atari [, lpt1-3 or port] [, pin] [, pad]; "
    "gameport [a, b, ab]; keys; mouse; api; none.\n\n"
    "Btns: pad buttons in the order of joystick buttons 1, 2, ...: b a c d x y z l r l2 r2 l3 r3 "
    "select start mode cross circle square triangle up down left right none. Empty: default.\n\n"
    "Keys: for keys, up down left right, then one key per button; for mouse, one key per button. "
    "lbutton rbutton mbutton ctrl alt shift space enter esc tab a-z 0-9 f1-f12 num0-num9 up down "
    "left right ...";

DLGPROC_DECL PadCfgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    char buf[24];
    int i;
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        for (i = 0; i < PAD_MAXJOY; i++) {
            wsprintf(buf, "Joystick %d", i + 1);
            SendDlgItemMessage(dlg, IDC_JOY, CB_ADDSTRING, 0, (LPARAM)(LPSTR)buf);
            if (!vj_cfg_read(i, CFG_DEVICE, g_ed[i][CFG_DEVICE], FIELD))
                lstrcpy(g_ed[i][CFG_DEVICE], vj_cfg_default(i));
            if (!vj_cfg_read(i, CFG_BUTTONS, g_ed[i][CFG_BUTTONS], FIELD))
                g_ed[i][CFG_BUTTONS][0] = 0;
            if (!vj_cfg_read(i, CFG_KEYS, g_ed[i][CFG_KEYS], FIELD))
                g_ed[i][CFG_KEYS][0] = 0;
        }
        for (i = 0; g_presets[i]; i++)
            SendDlgItemMessage(dlg, IDC_DEV, CB_ADDSTRING, 0, (LPARAM)(LPSTR)g_presets[i]);
        g_cur = 0;
        SendDlgItemMessage(dlg, IDC_JOY, CB_SETCURSEL, 0, 0);
        show(dlg);
        update_desc(dlg);
        SetTimer(dlg, 1, 100, NULL);
        return TRUE;
    case WM_TIMER:
        show_state(dlg);
        return TRUE;
    case WM_COMMAND:
        switch (CMD_ID(wp, lp)) {
        case IDC_JOY:
            if (CMD_CODE(wp, lp) == CBN_SELCHANGE) {
                fetch(dlg);
                i = (int)SendDlgItemMessage(dlg, IDC_JOY, CB_GETCURSEL, 0, 0);
                if (i >= 0 && i < PAD_MAXJOY)
                    g_cur = i;
                show(dlg);
                update_desc(dlg);
            }
            return TRUE;
        case IDC_DEV:
            if (CMD_CODE(wp, lp) == CBN_SELCHANGE) {
                i = (int)SendDlgItemMessage(dlg, IDC_DEV, CB_GETCURSEL, 0, 0);
                if (i >= 0 && g_presets[i]) {
                    SetDlgItemText(dlg, IDC_DEV, g_presets[i]);
                    update_desc(dlg);
                }
            } else if (CMD_CODE(wp, lp) == CBN_EDITCHANGE) {
                update_desc(dlg);
            }
            return TRUE;
        case IDC_BTN:
        case IDC_KEYS:
            if (CMD_CODE(wp, lp) == EN_CHANGE)
                update_desc(dlg);
            return TRUE;
        case IDC_DEFAULT:
            lstrcpy(g_ed[g_cur][CFG_DEVICE], vj_cfg_default(g_cur));
            g_ed[g_cur][CFG_BUTTONS][0] = 0;
            g_ed[g_cur][CFG_KEYS][0] = 0;
            show(dlg);
            update_desc(dlg);
            return TRUE;
        case IDC_VHELP:
            MessageBox(dlg, g_help, "PadPort settings", MB_OK);
            return TRUE;
        case IDC_APPLY:
            save(dlg);
            return TRUE;
        case IDOK:
            if (save(dlg)) {
                KillTimer(dlg, 1);
                EndDialog(dlg, 1);
            }
            return TRUE;
        case IDCANCEL:
            KillTimer(dlg, 1);
            EndDialog(dlg, 0);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

int vj_config(HWND parent, HINSTANCE inst)
{
    return DialogBox(inst, MAKEINTRESOURCE(IDD_PADCFG_), parent, (DLGPROC)PadCfgProc) == 1;
}
