/* padtest.c - host tests of the PADPORT core (src/pad/pad.c) against the pad model
 * (tests/sim/lptsim.c). Build and run: tests/host/run.sh
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../sim/lptsim.h"

static lptsim_t sim;
static gamesim_t game;
static uint64_t now;
static unsigned long io_count;

static void tick(void)
{
    now++;
    io_count++;
    lptsim_set_time(&sim, now);
    game.now = now;
}

static unsigned char sim_in(unsigned short port)
{
    tick();
    switch (port) {
    case 0x378: return sim.data;
    case 0x379: return lptsim_read_status(&sim);
    case 0x37A: return lptsim_read_ctrl(&sim);
    case 0x201: return gamesim_read(&game);
    }
    return 0xFF;
}

static void sim_out(unsigned short port, unsigned char v)
{
    tick();
    switch (port) {
    case 0x378: lptsim_write_data(&sim, v); break;
    case 0x37A: lptsim_write_ctrl(&sim, v); break;
    case 0x201: gamesim_write(&game); break;
    }
}

static int irq_depth;
#define PAD_IN(p) sim_in(p)
#define PAD_OUT(p, v) sim_out(p, v)
#define PAD_IRQ_OFF(f) ((f) = 0, irq_depth++)
#define PAD_IRQ_ON(f) ((void)(f), irq_depth--)
#include "../../src/pad/pad.c"

static int failures, checks;

#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

static void reset(void)
{
    lptsim_init(&sim);
    gamesim_init(&game);
    sim.data = 0;
}

static PADCFG cfg(const char *s)
{
    PADCFG c;
    int ok = pad_parse(&c, s);
    CHECK(ok, "pad_parse(\"%s\") failed", s);
    if (!c.port && c.lpt)
        c.port = 0x378;
    return c;
}

/* the PB_* bit of a model button */
static unsigned long pb(int lb)
{
    static const int m[LB_COUNT] = {
        PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_A, PB_B, PB_C, PB_X, PB_Y, PB_Z, PB_L, PB_R,
        PB_SELECT, PB_START, PB_MODE, PB_L2, PB_R2, PB_L3, PB_R3, PB_CROSS, PB_CIRCLE, PB_SQUARE, PB_TRIANGLE
    };
    return 1UL << m[lb];
}

static unsigned long pbs(uint32_t lbits)
{
    unsigned long r = 0;
    int i;
    for (i = 0; i < LB_COUNT; i++)
        if (lbits & (1u << i))
            r |= pb(i);
    return r;
}

#define L(b) (1u << (b))

static void test_parse(void)
{
    PADCFG c;
    char d[64];
    CHECK(pad_parse(&c, "snes, lpt1, 10") && c.type == PT_SNES && c.lpt == 1 && c.pin == 10 && c.nbtn == 8, "snes");
    CHECK(pad_parse(&c, "SNES lpt2 12 delay=3") && c.lpt == 2 && c.pin == 12 && c.delay == 3, "snes lpt2");
    CHECK(pad_parse(&c, "psx, 278, 13") && c.type == PT_PSX && c.port == 0x278 && c.lpt == 0 && c.pin == 13, "psx 278");
    CHECK(pad_parse(&c, "psx, 0x3BC") && c.port == 0x3BC && c.pin == 10, "psx 0x3bc");
    CHECK(pad_parse(&c, "nes,3bch,11") && c.port == 0x3BC && c.pin == 11, "nes 3bch");
    CHECK(pad_parse(&c, "fourscore, lpt1, 12, 2") && c.type == PT_FOURSCORE && c.pin == 12 && c.sub == 2, "fourscore");
    CHECK(pad_parse(&c, "snesmt lpt1 12 4") && c.type == PT_SNESMT && c.sub == 4 && c.pin == 12, "snesmt");
    CHECK(pad_parse(&c, "genesis lpt1") && c.type == PT_GENESIS && c.nbtn == 8, "genesis");
    CHECK(pad_parse(&c, "atari") && c.type == PT_ATARI && c.lpt == 1 && c.nbtn == 2, "atari");
    CHECK(pad_parse(&c, "gameport") && c.type == PT_GAMEPORT && c.port == 0x201 && c.pin == 0 && c.nbtn == 2, "gameport");
    CHECK(pad_parse(&c, "gameport, ab") && c.pin == 2 && c.nbtn == 4, "gameport ab");
    CHECK(pad_parse(&c, "gameport b") && c.pin == 1, "gameport b");
    CHECK(pad_parse(&c, "keys") && c.type == PT_KEYS && c.nkeys == 8 && c.nbtn == 4, "keys");
    CHECK(pad_parse(&c, "api") && c.type == PT_API && c.nbtn == 16, "api");
    CHECK(pad_parse(&c, "none") && c.type == PT_NONE, "none");
    CHECK(pad_parse(&c, "playstation lpt1 10 ; comment") && c.type == PT_PSX, "alias + comment");
    CHECK(!pad_parse(&c, "snes, lpt1, 9"), "pin 9 is an output");
    CHECK(!pad_parse(&c, "joypad"), "unknown type");
    CHECK(!pad_parse(&c, ""), "empty");
    CHECK(!pad_parse(&c, "snes, lpt1, 10, 2"), "sub for snes");
    CHECK(!pad_parse(&c, "snes delay=99999"), "delay range");
    CHECK(pad_parse(&c, "snes, lpt1, 10, delay=500, sync") && c.delay == 500 && c.sync == 1, "sync, long delay");
    pad_parse(&c, "snes");
    CHECK(pad_parse_buttons(&c, "a, b, l1, r1, start, none") == 6 && c.map[0] == PB_A && c.map[2] == PB_L &&
          c.map[5] == PB_NONE && c.nbtn == 6, "buttons");
    CHECK(!pad_parse_buttons(&c, "a, b, q") && c.nbtn == 6, "bad button keeps the map");
    pad_parse(&c, "keys");
    CHECK(pad_parse_keys(&c, "w, s, a, d, space, lctrl, enter") == 7 && c.keys[0] == 0x57 && c.keys[4] == 0x20 &&
          c.nbtn == 3, "keys list");
    CHECK(!pad_parse_keys(&c, "w, s, a"), "keys need 4 directions");
    CHECK(pad_find_key("NUM8", 4) && pad_find_key("num8", 4)->vk == 0x68, "num8");
    CHECK(pad_find_key("rctrl", 5)->ext == 1, "rctrl extended");
    CHECK(!pad_find_key("bogus", 5), "unknown key");
    pad_parse(&c, "snes, lpt1, 12");
    pad_describe(&c, d, sizeof(d));
    CHECK(!strcmp(d, "SNES pad (LPT1 pin 12)"), "describe: %s", d);
    pad_parse(&c, "fourscore, 278, 10, 2");
    pad_describe(&c, d, sizeof(d));
    CHECK(!strcmp(d, "NES Four Score pad 2 (278h pin 10)"), "describe: %s", d);
    pad_parse(&c, "gameport ab");
    pad_describe(&c, d, sizeof(d));
    CHECK(!strcmp(d, "Game port joystick A+B"), "describe: %s", d);
    pad_describe(&c, d, 8);
    CHECK(strlen(d) == 7, "describe truncates");
}

static void test_snes(void)
{
    static const int pins[5] = { 10, 12, 13, 15, 11 };
    PADCFG c[5];
    PADRAW r;
    PADSTATE st;
    char s[32];
    int i, k;
    reset();
    for (i = 0; i < 5; i++) {
        lptsim_attach(&sim, LS_SNES, pins[i], 0);
        sprintf(s, "snes, lpt1, %d", pins[i]);
        c[i] = cfg(s);
    }
    /* every button alone on every pad */
    static const int btn[12] = { LB_B, LB_Y, LB_SELECT, LB_START, LB_UP, LB_DOWN, LB_LEFT, LB_RIGHT, LB_A, LB_X, LB_L, LB_R };
    for (i = 0; i < 5; i++) {
        for (k = 0; k < 12; k++) {
            int j;
            for (j = 0; j < 5; j++)
                sim.conn[j].pad[0].buttons = (j == i) ? L(btn[k]) : L(btn[(k + j) % 12]) | L(btn[(k + 5) % 12]);
            CHECK(pad_read(&c[i], &r), "snes pad %d present", i + 1);
            CHECK(r.bits == pb(btn[k]), "snes pad %d button %d: bits %lx want %lx", i + 1, k, r.bits, pb(btn[k]));
        }
    }
    /* all pressed: the last bit after 16 must still say "present" */
    sim.conn[0].pad[0].buttons = 0xFFFFFF;
    CHECK(pad_read(&c[0], &r) && r.bits == pbs(L(LB_B)|L(LB_Y)|L(LB_SELECT)|L(LB_START)|L(LB_UP)|L(LB_DOWN)|L(LB_LEFT)|
          L(LB_RIGHT)|L(LB_A)|L(LB_X)|L(LB_L)|L(LB_R)), "snes all buttons %lx", r.bits);
    /* state: default map B A Y X L R Select Start, up+left */
    sim.conn[0].pad[0].buttons = L(LB_A) | L(LB_START) | L(LB_UP) | L(LB_LEFT);
    pad_read(&c[0], &r);
    pad_to_state(&c[0], &r, 0, &st);
    CHECK(st.present && st.x == 0 && st.y == 0 && st.buttons == ((1 << 1) | (1 << 7)), "snes state %lx x%u y%u",
          st.buttons, st.x, st.y);
    sim.conn[0].pad[0].buttons = L(LB_DOWN) | L(LB_RIGHT);
    pad_read(&c[0], &r);
    pad_to_state(&c[0], &r, 0, &st);
    CHECK(st.x == 65535U && st.y == 65535U && st.buttons == 0, "snes down right");
    sim.conn[0].pad[0].buttons = 0;
    pad_read(&c[0], &r);
    pad_to_state(&c[0], &r, 0, &st);
    CHECK(st.x == 32767 && st.y == 32767, "snes centre");
    /* nothing connected on pin 11: line pulled up -> absent */
    reset();
    c[0] = cfg("snes, lpt1, 11");
    CHECK(!pad_read(&c[0], &r) && r.bits == 0, "snes absent");
    c[0] = cfg("snes, lpt1, 11, always");
    CHECK(pad_read(&c[0], &r) && r.bits == 0, "snes always");
    /* no power: absent */
    reset();
    lptsim_attach(&sim, LS_SNES, 10, 0);
    c[0] = cfg("snes");
    CHECK(pad_read(&c[0], &r), "snes powered by the driver");
    CHECK(irq_depth == 0, "interrupts restored");
}

static void test_nes(void)
{
    PADCFG c;
    PADRAW r;
    int k;
    static const int btn[8] = { LB_A, LB_B, LB_SELECT, LB_START, LB_UP, LB_DOWN, LB_LEFT, LB_RIGHT };
    reset();
    lptsim_attach(&sim, LS_NES, 13, 0);
    c = cfg("nes, lpt1, 13");
    for (k = 0; k < 8; k++) {
        sim.conn[0].pad[0].buttons = L(btn[k]);
        CHECK(pad_read(&c, &r) && r.bits == pb(btn[k]), "nes button %d: %lx", k, r.bits);
    }
}

static void test_fourscore(void)
{
    PADCFG c[4];
    PADRAW r;
    int i;
    reset();
    lptsim_attach(&sim, LS_FOURSCORE, 10, 12);
    c[0] = cfg("fourscore, lpt1, 10, 1");
    c[1] = cfg("fourscore, lpt1, 12, 1");
    c[2] = cfg("fourscore, lpt1, 10, 2");
    c[3] = cfg("fourscore, lpt1, 12, 2");
    sim.conn[0].pad[0].buttons = L(LB_A);
    sim.conn[0].pad[1].buttons = L(LB_B);
    sim.conn[0].pad[2].buttons = L(LB_START) | L(LB_UP);
    sim.conn[0].pad[3].buttons = L(LB_RIGHT);
    {
        uint32_t want[4] = { L(LB_A), L(LB_B), L(LB_START) | L(LB_UP), L(LB_RIGHT) };
        for (i = 0; i < 4; i++)
            CHECK(pad_read(&c[i], &r) && r.bits == pbs(want[i]), "four score pad %d: %lx", i + 1, r.bits);
    }
    /* a plain NES pad is not a Four Score */
    reset();
    lptsim_attach(&sim, LS_NES, 10, 0);
    CHECK(!pad_read(&c[0], &r), "nes pad is not a four score");
}

static void test_multitap(void)
{
    PADCFG c[4];
    PADRAW r;
    int i;
    reset();
    lptsim_attach(&sim, LS_SNESMT, 10, 12);
    c[0] = cfg("snesmt, lpt1, 10, 1");
    c[1] = cfg("snesmt, lpt1, 12, 2");
    c[2] = cfg("snesmt, lpt1, 10, 3");
    c[3] = cfg("snesmt, lpt1, 12, 4");
    static const int b4[4] = { LB_A, LB_B, LB_X, LB_Y };
    for (i = 0; i < 4; i++)
        sim.conn[0].pad[i].buttons = L(b4[i]) | L(LB_L);
    for (i = 0; i < 4; i++)
        CHECK(pad_read(&c[i], &r) && r.bits == pbs(L(b4[i]) | L(LB_L)), "multitap pad %d: %lx", i + 1, r.bits);
}

static void test_psx(void)
{
    PADCFG c, c2;
    PADRAW r;
    PADSTATE st;
    int k;
    static const int btn[16] = { LB_SELECT, LB_START, LB_UP, LB_RIGHT, LB_DOWN, LB_LEFT, LB_L2, LB_R2, LB_L, LB_R,
                                 LB_TRIANGLE, LB_CIRCLE, LB_CROSS, LB_SQUARE, LB_L3, LB_R3 };
    reset();
    lptsim_attach(&sim, LS_PSX, 10, 0);
    lptsim_attach(&sim, LS_PSX, 13, 0);
    c = cfg("psx, lpt1, 10");
    c2 = cfg("psx, lpt1, 13");
    for (k = 0; k < 14; k++) {
        sim.conn[0].pad[0].buttons = L(btn[k]);
        sim.conn[1].pad[0].buttons = L(btn[(k + 3) % 14]);
        CHECK(pad_read(&c, &r) && r.bits == pb(btn[k]) && r.id == 0x41 && !(r.flags & PRF_ANALOG),
              "psx digital button %d: %lx id %x", k, r.bits, r.id);
        CHECK(pad_read(&c2, &r) && r.bits == pb(btn[(k + 3) % 14]), "psx pad 2 button %d", k);
    }
    /* digital pad: L3/R3 bits are not reported */
    sim.conn[0].pad[0].buttons = L(LB_L3);
    CHECK(pad_read(&c, &r) && r.bits == 0, "digital L3 ignored");
    /* DualShock analog */
    sim.conn[0].pad[0].analog = 1;
    sim.conn[0].pad[0].lx = 0x00;
    sim.conn[0].pad[0].ly = 0xFF;
    sim.conn[0].pad[0].rx = 0x80;
    sim.conn[0].pad[0].ry = 0x40;
    sim.conn[0].pad[0].buttons = L(LB_L3) | L(LB_CROSS);
    CHECK(pad_read(&c, &r) && r.id == 0x73 && (r.flags & PRF_ANALOG) && r.ax[0] == 0 && r.ax[1] == 0xFF &&
          r.ax[2] == 0x80 && r.ax[3] == 0x40 && r.bits == (pb(LB_L3) | pb(LB_CROSS)),
          "psx analog id %x ax %u %u %u %u bits %lx", r.id, r.ax[0], r.ax[1], r.ax[2], r.ax[3], r.bits);
    pad_to_state(&c, &r, 0, &st);
    CHECK(st.x == 0 && st.y == 65535U && st.z == 0x80 * 257 && st.r == 0x40 * 257 && st.naxes == 4 &&
          st.buttons == ((1 << 0) | (1 << 10)), "psx state x%u y%u z%u r%u b%lx", st.x, st.y, st.z, st.r, st.buttons);
    /* dpad overrides the stick */
    sim.conn[0].pad[0].buttons = L(LB_RIGHT);
    pad_read(&c, &r);
    pad_to_state(&c, &r, 0, &st);
    CHECK(st.x == 65535U && st.y == 65535U, "psx dpad over stick");
    /* nothing on pin 12 */
    c = cfg("psx, lpt1, 12");
    CHECK(!pad_read(&c, &r), "psx absent");
    CHECK(irq_depth == 0, "interrupts restored");
}

static void test_genesis(void)
{
    PADCFG c;
    PADRAW r;
    int k;
    static const int b3[8] = { LB_UP, LB_DOWN, LB_LEFT, LB_RIGHT, LB_A, LB_B, LB_C, LB_START };
    static const int b6[4] = { LB_X, LB_Y, LB_Z, LB_MODE };
    reset();
    lptsim_attach(&sim, LS_GENESIS3, 0, 0);
    c = cfg("genesis, lpt1");
    for (k = 0; k < 8; k++) {
        now += 3000;
        sim.conn[0].pad[0].buttons = L(b3[k]);
        CHECK(pad_read(&c, &r) && r.bits == pb(b3[k]) && !(r.flags & PRF_6BTN), "genesis3 button %d: %lx", k, r.bits);
    }
    reset();
    lptsim_attach(&sim, LS_GENESIS6, 0, 0);
    for (k = 0; k < 8; k++) {
        now += 3000;
        sim.conn[0].pad[0].buttons = L(b3[k]);
        CHECK(pad_read(&c, &r) && r.bits == pb(b3[k]) && (r.flags & PRF_6BTN), "genesis6 button %d: %lx", k, r.bits);
    }
    for (k = 0; k < 4; k++) {
        now += 3000;
        sim.conn[0].pad[0].buttons = L(b6[k]) | L(LB_A);
        CHECK(pad_read(&c, &r) && r.bits == (pb(b6[k]) | pb(LB_A)), "genesis6 extra %d: %lx", k, r.bits);
    }
    /* an Atari joystick on the Genesis circuit is not a Genesis pad */
    reset();
    lptsim_attach(&sim, LS_ATARI, 0, 0);
    CHECK(!pad_read(&c, &r), "atari is not genesis");
    CHECK(irq_depth == 0, "interrupts restored");
}

static void test_atari(void)
{
    PADCFG c;
    PADRAW r;
    reset();
    lptsim_attach(&sim, LS_ATARI, 0, 0);
    c = cfg("atari");
    sim.conn[0].pad[0].buttons = L(LB_UP) | L(LB_RIGHT) | L(LB_A);
    CHECK(pad_read(&c, &r) && r.bits == pbs(L(LB_UP) | L(LB_RIGHT) | L(LB_A)), "atari %lx", r.bits);
    sim.conn[0].pad[0].buttons = L(LB_DOWN) | L(LB_LEFT) | L(LB_B);
    CHECK(pad_read(&c, &r) && r.bits == pbs(L(LB_DOWN) | L(LB_LEFT) | L(LB_B)), "atari 2 %lx", r.bits);
}

static void test_gameport(void)
{
    PADCFG c;
    PADRAW r;
    PADSTATE st;
    PADCAL cal;
    reset();
    c = cfg("gameport");
    CHECK(!pad_read(&c, &r), "gameport empty");
    game.axis[0] = 400;
    game.axis[1] = 400;
    game.buttons = 0x02;
    memset(&cal, 0, sizeof(cal));
    CHECK(pad_read(&c, &r) && r.bits == (1UL << PB_B), "gameport A present %lx", r.bits);
    CHECK(r.ax[0] > 300 && r.ax[0] < 500, "gameport count %u", r.ax[0]);
    pad_to_state(&c, &r, &cal, &st);
    CHECK(st.x > 30000 && st.x < 36000 && st.buttons == 2, "gameport centre %u", st.x);
    game.axis[0] = 100;
    game.axis[1] = 900;
    pad_read(&c, &r);
    pad_to_state(&c, &r, &cal, &st);
    CHECK(st.x == 0 && st.y == 65535U, "gameport extremes %u %u", st.x, st.y);
    game.axis[0] = 900;
    pad_read(&c, &r);
    pad_to_state(&c, &r, &cal, &st);
    CHECK(st.x == 65535U, "gameport x max %u", st.x);
    game.axis[0] = 500;
    pad_read(&c, &r);
    pad_to_state(&c, &r, &cal, &st);
    CHECK(st.x > 30000 && st.x < 36000, "gameport recentre %u", st.x);
    c = cfg("gameport b");
    CHECK(!pad_read(&c, &r), "gameport B empty");
    game.axis[2] = 200;
    game.axis[3] = 300;
    game.buttons = 0x04;
    CHECK(pad_read(&c, &r) && r.bits == (1UL << PB_A) && r.ax[0] > 150 && r.ax[0] < 250, "gameport B %lx %u",
          r.bits, r.ax[0]);
    c = cfg("gameport ab");
    CHECK(pad_read(&c, &r) && (r.flags & PRF_RIGHT) && r.ax[2] > 150, "gameport AB");
    CHECK(irq_depth == 0, "interrupts restored");
}

static unsigned char held[256];
static int key_down(unsigned char vk) { return held[vk]; }

static void test_keys(void)
{
    PADCFG c;
    PADRAW r;
    PADSTATE st;
    pad_parse(&c, "keys");
    memset(held, 0, sizeof(held));
    held[0x26] = 1;   /* up */
    held[0x12] = 1;   /* alt: button 2 */
    pad_read_keys(&c, key_down, &r);
    pad_to_state(&c, &r, 0, &st);
    CHECK(st.present && st.y == 0 && st.x == 32767 && st.buttons == 2, "keys %lx y %u", st.buttons, st.y);
    /* mouse: cursor position -> X/Y, mouse buttons and keys as buttons */
    CHECK(pad_parse(&c, "mouse") && c.type == PT_MOUSE && c.nbtn == 3 && c.lpt == 0, "mouse");
    memset(held, 0, sizeof(held));
    held[0x02] = 1;   /* right button: button 2 */
    held[0x26] = 1;   /* up is not a mouse button */
    pad_read_mouse(&c, 639, 0, 640, 480, key_down, &r);
    pad_to_state(&c, &r, 0, &st);
    CHECK(st.present && st.x == 65535U && st.y == 0 && st.buttons == 2, "mouse %u %u %lx", st.x, st.y, st.buttons);
    pad_read_mouse(&c, 320, 240, 640, 480, key_down, &r);
    pad_to_state(&c, &r, 0, &st);
    CHECK(st.x > 32000 && st.x < 33500 && st.y > 32000 && st.y < 33500, "mouse centre %u %u", st.x, st.y);
    CHECK(pad_parse_keys(&c, "lbutton, space") == 2 && c.nbtn == 2, "mouse buttons list");
    held[0x20] = 1;
    pad_read_mouse(&c, -5, 900, 640, 480, key_down, &r);
    pad_to_state(&c, &r, 0, &st);
    CHECK(st.x == 0 && st.y == 65535U && st.buttons == 2, "mouse clamp, space %lx", st.buttons);
    CHECK(!pad_parse_keys(&c, ""), "mouse needs a button");
}

static void test_timing(void)
{
    PADCFG c;
    PADRAW r;
    reset();
    lptsim_attach(&sim, LS_SNES, 10, 0);
    c = cfg("snes");
    io_count = 0;
    pad_read(&c, &r);
    printf("SNES read: %lu I/O accesses (about %lu us on ISA)\n", io_count, io_count);
    reset();
    lptsim_attach(&sim, LS_PSX, 10, 0);
    sim.conn[0].pad[0].analog = 1;
    c = cfg("psx");
    io_count = 0;
    pad_read(&c, &r);
    printf("PSX analog read: %lu I/O accesses\n", io_count);
}

int main(void)
{
    test_parse();
    test_snes();
    test_nes();
    test_fourscore();
    test_multitap();
    test_psx();
    test_genesis();
    test_atari();
    test_gameport();
    test_keys();
    test_timing();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
