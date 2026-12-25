/* joydrv.h - joystick driver interface of MMSYSTEM (Windows 3.0 MME, 3.1, 9x) and WINMM
 * (Windows NT): messages, errors and structures with their exact layouts. */
#ifndef JOYDRV_H
#define JOYDRV_H

#ifndef DRV_LOAD
#define DRV_LOAD            0x0001
#define DRV_ENABLE          0x0002
#define DRV_OPEN            0x0003
#define DRV_CLOSE           0x0004
#define DRV_DISABLE         0x0005
#define DRV_FREE            0x0006
#define DRV_CONFIGURE       0x0007
#define DRV_QUERYCONFIGURE  0x0008
#define DRV_INSTALL         0x0009
#define DRV_REMOVE          0x000A
#endif
#ifndef DRV_RESERVED
#define DRV_RESERVED        0x0800
#endif
#ifndef DRVCNF_RESTART
#define DRVCNF_CANCEL       0x0000
#define DRVCNF_OK           0x0001
#define DRVCNF_RESTART      0x0002
#endif

#define JDD_GETNUMDEVS      (DRV_RESERVED + 0x0001)
#define JDD_GETDEVCAPS      (DRV_RESERVED + 0x0002)
#define JDD_GETPOS          (DRV_RESERVED + 0x0101)
#define JDD_SETCALIBRATION  (DRV_RESERVED + 0x0102)
#define JDD_CONFIGCHANGED   (DRV_RESERVED + 0x0103)
#define JDD_GETPOSEX        (DRV_RESERVED + 0x0104)

#define JOYERR_NOERROR      0
#define JOYERR_PARMS        165
#define JOYERR_NOCANDO      166
#define JOYERR_UNPLUGGED    167

#define JOYCAPS_HASZ        0x0001
#define JOYCAPS_HASR        0x0002
#define JOYCAPS_HASU        0x0004
#define JOYCAPS_HASV        0x0008
#define JOYCAPS_HASPOV      0x0010

#define JOY_POVCENTERED     0xFFFF

#define VJ_MID              1        /* MM_MICROSOFT */
#define VJ_PID              12       /* MM_PC_JOYSTICK */

/* Win16 structures (WORD fields, byte packed) */
#pragma pack(push, 1)
typedef struct {
    unsigned short wXpos, wYpos, wZpos, wButtons;
} JOYINFO16;

typedef struct {
    unsigned short wMid, wPid;
    char szPname[32];
    unsigned short wXmin, wXmax, wYmin, wYmax, wZmin, wZmax;
    unsigned short wNumButtons, wPeriodMin, wPeriodMax;
    /* Windows 95 */
    unsigned short wRmin, wRmax, wUmin, wUmax, wVmin, wVmax;
    unsigned short wCaps, wMaxAxes, wNumAxes, wMaxButtons;
    char szRegKey[32];
    char szOEMVxD[260];
} JOYCAPS16;

typedef struct {
    unsigned short wXbase, wXdelta, wYbase, wYdelta, wZbase, wZdelta;
} JOYCAL16;
#pragma pack(pop)

/* JOYINFOEX (Windows 95 / NT 4): DWORD fields, same layout in 16 and 32 bit */
typedef struct {
    unsigned long dwSize, dwFlags;
    unsigned long dwXpos, dwYpos, dwZpos, dwRpos, dwUpos, dwVpos;
    unsigned long dwButtons, dwButtonNumber, dwPOV, dwReserved1, dwReserved2;
} JOYINFOEXX;

/* program controlled joystick (PadSetState): axes 0-65535, buttons bit 0 = button 1 */
typedef struct {
    unsigned short x, y, z, r;
    unsigned long buttons;
} PADFEED;

#endif
