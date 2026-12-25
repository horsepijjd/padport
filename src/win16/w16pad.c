/* w16pad.c - the PADPORT core (src/pad/pad.c) for 16-bit Windows: direct port I/O, delays on
 * port 80h (never trapped by Windows), interrupts disabled with CLI and re-enabled with an
 * explicit STI (POPF does not restore IF in protected mode when IOPL < CPL). */
#include <conio.h>

#pragma intrinsic(inp, outp)

unsigned w16_irq_off(void);
#pragma aux w16_irq_off = "pushf" "pop ax" "cli" value [ax] modify exact [ax];
void w16_irq_on(unsigned f);
#pragma aux w16_irq_on = "test ah, 2" "jz short noint" "sti" "noint:" parm [ax] modify exact [];

static void w16_delay(unsigned us)
{
    while (us--)
        (void)inp(0x80);
}

#define PAD_IN(p)       ((unsigned char)inp(p))
#define PAD_OUT(p, v)   outp((p), (v))
#define PAD_DELAY(us)   w16_delay(us)
#define PAD_IRQ_OFF(f)  ((f) = w16_irq_off())
#define PAD_IRQ_ON(f)   w16_irq_on(f)

#include "../pad/pad.c"
