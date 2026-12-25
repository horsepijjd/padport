/* padcfg.h - settings dialog of PADPORT.DRV (Win16) and PADPORT.DLL (NT), resource ids */
#ifndef PADCFG__H
#define PADCFG__H

#define IDD_PADCFG_  100
#define IDC_JOY      201
#define IDC_DEV      202
#define IDC_BTN      203
#define IDC_KEYS     204
#define IDC_STATE    205
#define IDC_APPLY    206
#define IDC_DEFAULT  207
#define IDC_DESC     208
#define IDC_VHELP     209

#ifndef RC_INVOKED
/* provided by the driver */
enum { CFG_DEVICE, CFG_BUTTONS, CFG_KEYS };
int vj_cfg_read(int joy, int field, char *buf, int size);      /* 0 = not set */
int vj_cfg_write(int joy, int field, const char *value);       /* "" deletes; 0 = failed */
void vj_cfg_apply(void);                                       /* reload everywhere */
int vj_cfg_state(int joy, PADSTATE *s);                         /* current state, 0 = not connected */
const char *vj_cfg_default(int joy);
/* the dialog (padcfg.c); returns 1 if settings were saved */
int vj_config(HWND parent, HINSTANCE inst);
#endif

#endif
