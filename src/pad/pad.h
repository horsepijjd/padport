/* pad.h - shared core of PADPORT: console pads on the parallel port, the PC game port,
 * configuration strings and key names. Compiled into PADPORT.DRV (Win16), PADMAP.EXE (Win16),
 * PADPORT.SYS (NT kernel), PADPORT.DLL (NT) and the host tests.
 *
 * The platform defines before including pad.c (see padio.h):
 *   PAD_IN(port)        read a byte from an I/O port
 *   PAD_OUT(port, v)    write a byte to an I/O port
 *   PAD_DELAY(us)       wait about us microseconds
 *   PAD_IRQ_OFF(f)      disable interrupts, saving the previous state in f (unsigned)
 *   PAD_IRQ_ON(f)       restore the interrupt state saved in f
 */
#ifndef PAD_H
#define PAD_H

#ifndef PAD_FAR
#define PAD_FAR
#endif

/* device types */
#define PT_NONE      0
#define PT_KEYS      1   /* keyboard keys (read by the platform) */
#define PT_API       2   /* state set by a program (PadSetState) */
#define PT_MOUSE     3   /* mouse: cursor position as X/Y, mouse buttons (read by the platform) */
#define PT_GAMEPORT  4   /* analog joystick on the game port (201h) */
#define PT_SNES      5   /* SNES pad on the parallel port (SNESKey / DirectPad Pro circuit) */
#define PT_NES       6   /* NES pad */
#define PT_FOURSCORE 7   /* NES Four Score, pads 1/2 of a data line */
#define PT_SNESMT    8   /* SNES MultiTap (SNESKey circuit), pads 1-4 */
#define PT_PSX       9   /* PlayStation pad, digital / DualShock analog (DirectPad Pro circuit) */
#define PT_GENESIS  10   /* Sega Genesis / Mega Drive 3 and 6 button pad (SNESKey circuit) */
#define PT_ATARI    11   /* Atari 2600 / DB9 digital joystick (SNESKey circuit) */
#define PT_COUNT    12

/* unified button bits of PADRAW.bits */
#define PB_UP        0
#define PB_DOWN      1
#define PB_LEFT      2
#define PB_RIGHT     3
#define PB_A         4
#define PB_B         5
#define PB_C         6
#define PB_D         7
#define PB_X         8
#define PB_Y         9
#define PB_Z        10
#define PB_L        11   /* L, L1 */
#define PB_R        12   /* R, R1 */
#define PB_L2       13
#define PB_R2       14
#define PB_L3       15
#define PB_R3       16
#define PB_SELECT   17
#define PB_START    18
#define PB_MODE     19
#define PB_CROSS    20
#define PB_CIRCLE   21
#define PB_SQUARE   22
#define PB_TRIANGLE 23
#define PB_COUNT    24
#define PB_NONE   0xFF

#define PAD_MAXBTN  16   /* joystick buttons per device */
#define PAD_MAXJOY  16   /* joysticks per driver (MMSYSTEM 3.x and NT 3.1 use 2) */

/* PADRAW.flags */
#define PRF_PRESENT  0x01   /* a controller answered */
#define PRF_ANALOG   0x02   /* ax[] valid (PSX analog mode, game port) */
#define PRF_6BTN     0x04   /* Genesis 6 button pad */
#define PRF_RIGHT    0x08   /* ax[2], ax[3] valid (right stick / Z, R) */

/* raw reading of a device */
typedef struct {
    unsigned long bits;       /* PB_* bits, 1 = pressed */
    unsigned short ax[4];     /* LX, LY, RX, RY: 0-255 (PSX) or counts (game port) */
    unsigned char flags;
    unsigned char id;         /* PSX device id byte */
} PADRAW;

/* state reported to Windows: axes 0-65535, 32767 = centre */
typedef struct {
    unsigned short x, y, z, r;
    unsigned long buttons;    /* bit n = joystick button n+1 */
    unsigned char present;
    unsigned char naxes;      /* 2 or 4 */
} PADSTATE;

/* game port auto calibration (range seen so far) */
typedef struct {
    unsigned short min[4], max[4];
    unsigned char valid;
} PADCAL;

/* configuration of one joystick (pad_parse) */
typedef struct {
    unsigned char type;       /* PT_* */
    unsigned char pin;        /* data pin (DB25 pin 10-13, 15; 1, 14, 16, 17), game port stick 0/1 */
    unsigned char sub;        /* Four Score pad 1-2, MultiTap pad 1-4 */
    unsigned short delay;     /* microseconds per half clock, 0 = default of the type */
    unsigned char lpt;        /* LPTn given (1-3), 0 = port given in hex */
    unsigned char always;     /* report present even when the pad does not answer */
    unsigned char sync;       /* wait by reading the status register (emulators, pipes) */
    unsigned short port;      /* I/O base (0 = resolve lpt) */
    unsigned char nbtn;       /* joystick buttons */
    unsigned char map[PAD_MAXBTN];  /* joystick button n -> PB_* */
    unsigned char nkeys;      /* keys source: number of entries in keys[] */
    unsigned char keys[4 + PAD_MAXBTN]; /* keys: VK of up, down, left, right, button 1..; mouse: buttons */
} PADCFG;

/* key name table (keys source, PADMAP) */
typedef struct {
    const char *name;
    unsigned char vk;         /* Windows virtual key */
    unsigned char scan;       /* set 1 scan code */
    unsigned char ext;        /* 1 = extended (E0) key */
} PADKEY;

extern const PADKEY pad_keys[];
extern const char *const pad_type_names[PT_COUNT];
extern const char *const pad_button_names[PB_COUNT];

/* configuration: device string "type [, port] [, pin] [, options]"; returns 0 if invalid */
int pad_parse(PADCFG *c, const char PAD_FAR *s);
/* button order "b, a, y, x"; returns the number of buttons (0 = invalid, map unchanged) */
int pad_parse_buttons(PADCFG *c, const char PAD_FAR *s);
/* keys source: "up, down, left, right, ctrl, alt"; returns the number of keys */
int pad_parse_keys(PADCFG *c, const char PAD_FAR *s);
/* default button map of the type */
void pad_default_map(PADCFG *c);
/* key name -> table entry (case insensitive), NULL if unknown */
const PADKEY *pad_find_key(const char PAD_FAR *name, int len);
const PADKEY *pad_key_by_vk(unsigned char vk);
/* type name, description of a configured device ("SNES pad, LPT1 pin 10") */
void pad_describe(const PADCFG *c, char *buf, int size);

/* hardware: reads a parallel port or game port device; returns 1 if a controller answered */
int pad_read(const PADCFG *c, PADRAW *r);
/* reads the game port (base 201h normally): axes = mask of the axes to time (bit 0-3),
   timeout in port reads; ax[0..3] counts (0 = not connected), bits A-D buttons */
int pad_read_gameport(unsigned short port, unsigned char axes, unsigned short timeout, PADRAW *r);
/* keys source: reads the keys with down(vk) != 0 when the key is held */
void pad_read_keys(const PADCFG *c, int (*down)(unsigned char vk), PADRAW *r);
/* mouse source: cursor (x, y) on a w x h screen -> X/Y; buttons from keys[] (lbutton...) */
void pad_read_mouse(const PADCFG *c, long x, long y, long w, long h, int (*down)(unsigned char vk), PADRAW *r);
/* raw -> joystick state (applies the button map, digital directions, analog axes) */
void pad_to_state(const PADCFG *c, const PADRAW *r, PADCAL *cal, PADSTATE *s);

/* status register bit and inversion of a DB25 pin; returns 0 if the pin is not an input */
int pad_pin_bit(unsigned char pin, unsigned char *reg, unsigned char *mask, unsigned char *inv);

#endif
