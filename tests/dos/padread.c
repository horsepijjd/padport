/* padread.c - PADREAD.EXE, DOS test tool of the PADPORT core: reads devices with the same code
 * as PADPORT.DRV and prints their state.
 *
 *   padread [/n COUNT] [/d MS] DEVICE [DEVICE...]
 *
 * DEVICE: same syntax as PADPORT ("snes,lpt1,10" - no spaces, or quoted). Each line shows, per
 * device, "P" (present) or "-", the X and Y axes and the pressed buttons in hex (bit 0 =
 * joystick button 1) and the raw PB_* bits. COUNT readings (default 1) DMS milliseconds apart.
 * Exit status: number of devices that did not answer in the last reading.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>
#include <dos.h>
#include <i86.h>

#pragma intrinsic(inp, outp)

static unsigned dos_irq_off(void);
#pragma aux dos_irq_off = "pushf" "pop ax" "cli" value [ax] modify exact [ax];
static void dos_irq_on(unsigned f);
#pragma aux dos_irq_on = "test ah, 2" "jz short noint" "sti" "noint:" parm [ax] modify exact [];

static void dos_delay(unsigned us)
{
    while (us--)
        (void)inp(0x80);
}

#define PAD_IN(p)       ((unsigned char)inp(p))
#define PAD_OUT(p, v)   outp((p), (v))
#define PAD_DELAY(us)   dos_delay(us)
#define PAD_IRQ_OFF(f)  ((f) = dos_irq_off())
#define PAD_IRQ_ON(f)   dos_irq_on(f)
#include "../../src/pad/pad.c"

#define MAXDEV 8

int main(int argc, char **argv)
{
    PADCFG c[MAXDEV];
    PADCAL cal[MAXDEV];
    PADRAW r;
    PADSTATE s;
    unsigned short far *bda = (unsigned short far *)MK_FP(0x40, 8);
    long count = 1, ms = 100, k;
    int n = 0, i, missing = 0;

    for (i = 1; i < argc; i++) {
        if (!stricmp(argv[i], "/n") && i + 1 < argc) {
            count = atol(argv[++i]);
        } else if (!stricmp(argv[i], "/d") && i + 1 < argc) {
            ms = atol(argv[++i]);
        } else if (n < MAXDEV) {
            if (!pad_parse(&c[n], argv[i])) {
                printf("invalid device: %s\n", argv[i]);
                return 100;
            }
            if (c[n].lpt)
                c[n].port = bda[c[n].lpt - 1];
            memset(&cal[n], 0, sizeof(cal[n]));
            n++;
        }
    }
    if (!n) {
        printf("usage: padread [/n count] [/d ms] device...  (device: snes,lpt1,10)\n");
        return 100;
    }
    for (i = 0; i < n; i++) {
        char d[48];
        pad_describe(&c[i], d, sizeof(d));
        printf("%d: %s, port %Xh\n", i + 1, d, c[i].port);
    }
    for (k = 0; k < count; k++) {
        missing = 0;
        for (i = 0; i < n; i++) {
            pad_read(&c[i], &r);
            pad_to_state(&c[i], &r, &cal[i], &s);
            if (!s.present)
                missing++;
            printf("%c x%5u y%5u b%04lX r%06lX  ", s.present ? 'P' : '-', s.x, s.y, s.buttons, r.bits);
        }
        printf("\n");
        if (k + 1 < count)
            delay((unsigned)ms);
    }
    return missing;
}
