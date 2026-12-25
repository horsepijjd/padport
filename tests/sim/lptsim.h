/* lptsim.h - model of console pads wired to a PC parallel port (SNESKey / DirectPad Pro
 * circuits) and of an analog game port. Used by the host tests of the PADPORT core and by the
 * emulator device that lets SNESKey and PADPORT be tested without real hardware.
 *
 * The model only sees pin levels: the parallel port register logic (inverted BUSY, STROBE,
 * AUTOFEED, SELECTIN) is applied by lptsim_read_status / lptsim_read_ctrl.
 */
#ifndef LPTSIM_H
#define LPTSIM_H

#include <stdint.h>

/* pad kinds */
enum {
    LS_NONE, LS_SNES, LS_NES, LS_FOURSCORE, LS_SNESMT, LS_PSX, LS_GENESIS3, LS_GENESIS6, LS_ATARI
};

/* buttons of the model, 1 = pressed (bit numbers) */
enum {
    LB_UP, LB_DOWN, LB_LEFT, LB_RIGHT, LB_A, LB_B, LB_C, LB_X, LB_Y, LB_Z, LB_L, LB_R,
    LB_SELECT, LB_START, LB_MODE, LB_L2, LB_R2, LB_L3, LB_R3, LB_CROSS, LB_CIRCLE, LB_SQUARE,
    LB_TRIANGLE, LB_COUNT
};

#define LS_MAXPADS 8

typedef struct {
    uint32_t buttons;       /* LB_* bits */
    uint8_t lx, ly, rx, ry; /* PSX analog sticks */
    uint8_t analog;         /* PSX: 1 = DualShock in analog mode (id 73h) */
} lspad_t;

typedef struct {
    int kind;               /* LS_* of the connection */
    int pin;                /* data pin (DB25), MultiTap / Four Score: first data line */
    int pin2;               /* Four Score / MultiTap: second data line (0 = none) */
    lspad_t pad[4];         /* pads (Four Score / MultiTap: 4) */
    /* state */
    uint32_t sr[4];         /* shift registers (1 bits = line high) */
    int latch, clock;
    int psx_sel, psx_bit, psx_byte, psx_out, psx_active;
    uint8_t psx_cmd, psx_resp[10];
    int psx_len;
    int gen_cycle, gen_th;
    uint64_t gen_last;
} lsconn_t;

typedef struct {
    uint8_t data, ctrl;     /* register values written by the PC */
    lsconn_t conn[LS_MAXPADS];
    int nconn;
    uint64_t now;           /* microseconds */
} lptsim_t;

void lptsim_init(lptsim_t *s);
/* adds a connection; returns its index or -1 */
int lptsim_attach(lptsim_t *s, int kind, int pin, int pin2);
void lptsim_write_data(lptsim_t *s, uint8_t v);
void lptsim_write_ctrl(lptsim_t *s, uint8_t v);
uint8_t lptsim_read_status(lptsim_t *s);
uint8_t lptsim_read_ctrl(lptsim_t *s);
void lptsim_set_time(lptsim_t *s, uint64_t us);

/* analog game port (201h): axis values in microseconds of one-shot time, buttons A-D */
typedef struct {
    uint16_t axis[4];       /* 0 = not connected */
    uint8_t buttons;        /* bit 0-3 = button A1, A2, B1, B2 pressed */
    uint64_t fired;         /* time of the last write */
    uint64_t now;
} gamesim_t;

void gamesim_init(gamesim_t *g);
void gamesim_write(gamesim_t *g);
uint8_t gamesim_read(gamesim_t *g);

#endif
