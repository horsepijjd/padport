/* padioctl.h - interface between PADPORT.SYS (kernel) and PADPORT.DLL / PADSET.EXE (Windows NT)
 *
 * Device \Device\PadPort, user mode name \\.\PADPORT. Settings: values JoystickN (REG_SZ, same
 * syntax as PADPORT.DRV) of HKLM\System\CurrentControlSet\Services\PadPort\Parameters; the kernel
 * driver touches only the ports given there (lpt1 = 378h, lpt2 = 278h, lpt3 = 3BCh).
 */
#ifndef PADIOCTL_H
#define PADIOCTL_H

#define PADPORT_CTL(n) ((0x22UL << 16) | ((0x800UL + (n)) << 2))  /* FILE_DEVICE_UNKNOWN, METHOD_BUFFERED */

/* in: ULONG joystick (0-based); out: PADRAWIO */
#define IOCTL_PADPORT_READ     PADPORT_CTL(1)
/* in: PADSET_FEED */
#define IOCTL_PADPORT_FEED     PADPORT_CTL(2)
/* reads the settings from the registry again */
#define IOCTL_PADPORT_RELOAD   PADPORT_CTL(3)
/* out: ULONG version */
#define IOCTL_PADPORT_VERSION  PADPORT_CTL(4)

#define PADPORT_VERSION 0x0100

#define PADPORT_PARAMS_KEY "System\\CurrentControlSet\\Services\\PadPort\\Parameters"

typedef struct {
    unsigned long type;       /* PT_* the kernel driver uses for this joystick */
    unsigned long port;       /* I/O base */
    unsigned long bits;       /* PADRAW.bits */
    unsigned short ax[4];
    unsigned char flags, id, pad[2];
} PADRAWIO;

typedef struct {
    unsigned long joystick;   /* 0-based */
    unsigned short x, y, z, r;
    unsigned long buttons;
} PADSET_FEED;

#endif
