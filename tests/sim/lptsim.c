/* lptsim.c - model of console pads on a parallel port (see lptsim.h) */
#include <string.h>
#include "lptsim.h"

#define B(p, b) (((p)->buttons >> (b)) & 1u)

void lptsim_init(lptsim_t *s)
{
    memset(s, 0, sizeof(*s));
    s->ctrl = 0x0C;
}

int lptsim_attach(lptsim_t *s, int kind, int pin, int pin2)
{
    lsconn_t *c;
    if (s->nconn >= LS_MAXPADS)
        return -1;
    c = &s->conn[s->nconn];
    memset(c, 0, sizeof(*c));
    c->kind = kind;
    c->pin = pin;
    c->pin2 = pin2;
    c->psx_out = 1;
    c->gen_th = 1;
    return s->nconn++;
}

void lptsim_set_time(lptsim_t *s, uint64_t us)
{
    s->now = us;
}

/* 16 bit SNES register, line levels (1 = high = released), serial input low */
static uint32_t snes_load(const lspad_t *p)
{
    static const int order[12] = { LB_B, LB_Y, LB_SELECT, LB_START, LB_UP, LB_DOWN, LB_LEFT, LB_RIGHT,
                                   LB_A, LB_X, LB_L, LB_R };
    uint32_t r = 0xF000;   /* bits 12-15: standard pad id, high */
    int i;
    for (i = 0; i < 12; i++)
        if (!B(p, order[i]))
            r |= 1u << i;
    return r;
}

static uint32_t nes_load(const lspad_t *p)
{
    static const int order[8] = { LB_A, LB_B, LB_SELECT, LB_START, LB_UP, LB_DOWN, LB_LEFT, LB_RIGHT };
    uint32_t r = 0;
    int i;
    for (i = 0; i < 8; i++)
        if (!B(p, order[i]))
            r |= 1u << i;
    return r;
}

static void psx_prepare(lsconn_t *c)
{
    const lspad_t *p = &c->pad[0];
    static const int order[16] = { LB_SELECT, LB_L3, LB_R3, LB_START, LB_UP, LB_RIGHT, LB_DOWN, LB_LEFT,
                                   LB_L2, LB_R2, LB_L, LB_R, LB_TRIANGLE, LB_CIRCLE, LB_CROSS, LB_SQUARE };
    unsigned w = 0xFFFF;
    int i;
    for (i = 0; i < 16; i++)
        if (B(p, order[i]))
            w &= ~(1u << i);
    if (!p->analog)
        w |= 0x06;   /* digital pad: L3 / R3 not present */
    c->psx_resp[0] = 0xFF;
    c->psx_resp[1] = p->analog ? 0x73 : 0x41;
    c->psx_resp[2] = 0x5A;
    c->psx_resp[3] = (uint8_t)w;
    c->psx_resp[4] = (uint8_t)(w >> 8);
    c->psx_resp[5] = p->rx;
    c->psx_resp[6] = p->ry;
    c->psx_resp[7] = p->lx;
    c->psx_resp[8] = p->ly;
    c->psx_len = p->analog ? 9 : 5;
}

static void conn_data(lptsim_t *s, lsconn_t *c, uint8_t old, uint8_t v)
{
    int clk, oclk, lat, i;
    switch (c->kind) {
    case LS_SNES: case LS_NES: case LS_FOURSCORE: case LS_SNESMT:
        clk = v & 1;
        oclk = old & 1;
        lat = (v >> 1) & 1;
        if (lat) {
            if (c->kind == LS_SNES) {
                c->sr[0] = snes_load(&c->pad[0]);
            } else if (c->kind == LS_NES) {
                c->sr[0] = nes_load(&c->pad[0]);
            } else if (c->kind == LS_FOURSCORE) {
                /* first line: pads 1, 3, signature 0x10 (bit 19 low); second: pads 2, 4, bit 18 */
                c->sr[0] = nes_load(&c->pad[0]) | (nes_load(&c->pad[2]) << 8) | (0xF7u << 16);
                c->sr[1] = nes_load(&c->pad[1]) | (nes_load(&c->pad[3]) << 8) | (0xFBu << 16);
            } else {
                for (i = 0; i < 4; i++)
                    c->sr[i] = snes_load(&c->pad[i]);
            }
        } else if (clk && !oclk) {
            for (i = 0; i < 4; i++)
                c->sr[i] >>= 1;   /* serial input tied low */
        }
        c->latch = lat;
        c->clock = clk;
        break;
    case LS_PSX: {
        int att = (v >> 1) & 1, oatt = (old >> 1) & 1;
        clk = (v >> 2) & 1;
        oclk = (old >> 2) & 1;
        if (att && !oatt) {
            c->psx_active = 0;
            c->psx_out = 1;
        } else if (!att && oatt) {
            c->psx_active = 1;
            c->psx_byte = 0;
            c->psx_bit = 0;
            c->psx_cmd = 0;
            c->psx_out = 1;
            psx_prepare(c);
        }
        if (c->psx_active && !att) {
            if (!clk && oclk) {
                /* falling edge: next data bit */
                c->psx_out = c->psx_byte < c->psx_len ? (c->psx_resp[c->psx_byte] >> c->psx_bit) & 1 : 1;
            } else if (clk && !oclk) {
                /* rising edge: sample the command bit */
                if (v & 1)
                    c->psx_cmd |= (uint8_t)(1 << c->psx_bit);
                if (++c->psx_bit == 8) {
                    if (c->psx_byte == 0 && c->psx_cmd != 0x01)
                        c->psx_active = 0;
                    c->psx_byte++;
                    c->psx_bit = 0;
                    c->psx_cmd = 0;
                    c->psx_out = 1;
                }
            }
        }
        break;
    }
    default:
        break;
    }
    (void)s;
}

void lptsim_write_data(lptsim_t *s, uint8_t v)
{
    uint8_t old = s->data;
    int i;
    s->data = v;
    for (i = 0; i < s->nconn; i++)
        conn_data(s, &s->conn[i], old, v);
}

static int pin14_level(const lptsim_t *s)
{
    return !(s->ctrl & 2);
}

void lptsim_write_ctrl(lptsim_t *s, uint8_t v)
{
    int i, th, oth = pin14_level(s);
    s->ctrl = v;
    th = pin14_level(s);
    if (th == oth)
        return;
    for (i = 0; i < s->nconn; i++) {
        lsconn_t *c = &s->conn[i];
        if (c->kind != LS_GENESIS3 && c->kind != LS_GENESIS6)
            continue;
        if (s->now - c->gen_last > 1500)
            c->gen_cycle = th ? 0 : 1;
        else
            c->gen_cycle = (c->gen_cycle + 1) & 7;
        c->gen_last = s->now;
        c->gen_th = th;
    }
}

/* pins driven low by the pads: bit n = DB25 pin n */
static uint32_t pulled_low(const lptsim_t *s)
{
    uint32_t low = 0;
    int i, j, pw;
    for (i = 0; i < s->nconn; i++) {
        const lsconn_t *c = &s->conn[i];
        const lspad_t *p = &c->pad[0];
        switch (c->kind) {
        case LS_SNES: case LS_NES: case LS_FOURSCORE:
            if (!(s->data & 0xFC))
                break;          /* no power */
            if (!(c->sr[0] & 1))
                low |= 1u << c->pin;
            if (c->kind == LS_FOURSCORE && c->pin2 && !(c->sr[1] & 1))
                low |= 1u << c->pin2;
            break;
        case LS_SNESMT:
            if (!(s->data & 0xF8))
                break;
            j = (s->data & 0x04) ? 0 : 2;   /* select (pin 4) high: pads 1-2, low: pads 3-4 */
            if (!(c->sr[j] & 1))
                low |= 1u << c->pin;
            if (c->pin2 && !(c->sr[j + 1] & 1))
                low |= 1u << c->pin2;
            break;
        case LS_PSX:
            if (!(s->data & 0xF8))
                break;
            if (c->psx_active && !c->psx_out)
                low |= 1u << c->pin;
            break;
        case LS_GENESIS3: case LS_GENESIS6: {
            int cyc = c->gen_cycle, six = c->kind == LS_GENESIS6;
            int u, d, l, r, f6, f9;
            pw = s->data & 0x07;
            if (!pw)
                break;
            if (s->now - c->gen_last > 1500)
                cyc = c->gen_th ? 0 : 1;
            if (c->gen_th) {
                u = B(p, LB_UP); d = B(p, LB_DOWN); l = B(p, LB_LEFT); r = B(p, LB_RIGHT);
                f6 = B(p, LB_B); f9 = B(p, LB_C);
                if (six && cyc == 6) {
                    u = B(p, LB_Z); d = B(p, LB_Y); l = B(p, LB_X); r = B(p, LB_MODE);
                }
            } else {
                u = B(p, LB_UP); d = B(p, LB_DOWN); l = 1; r = 1;
                f6 = B(p, LB_A); f9 = B(p, LB_START);
                if (six && cyc == 5) {
                    u = 1; d = 1;
                } else if (six && cyc == 7) {
                    u = d = l = r = 0;
                }
            }
            if (u) low |= 1u << 11;
            if (d) low |= 1u << 10;
            if (l) low |= 1u << 12;
            if (r) low |= 1u << 13;
            if (f6) low |= 1u << 15;
            if (f9) low |= 1u << 1;
            break;
        }
        case LS_ATARI:
            if (B(p, LB_UP)) low |= 1u << 11;
            if (B(p, LB_DOWN)) low |= 1u << 10;
            if (B(p, LB_LEFT)) low |= 1u << 12;
            if (B(p, LB_RIGHT)) low |= 1u << 13;
            if (B(p, LB_A)) low |= 1u << 15;
            if (B(p, LB_B)) low |= 1u << 1;
            break;
        default:
            break;
        }
    }
    return low;
}

uint8_t lptsim_read_status(lptsim_t *s)
{
    uint32_t low = pulled_low(s);
    uint8_t v = 0x07;
    if (low & (1u << 11)) v |= 0x80;   /* BUSY is inverted */
    if (!(low & (1u << 10))) v |= 0x40;
    if (!(low & (1u << 12))) v |= 0x20;
    if (!(low & (1u << 13))) v |= 0x10;
    if (!(low & (1u << 15))) v |= 0x08;
    return v;
}

uint8_t lptsim_read_ctrl(lptsim_t *s)
{
    uint32_t low = pulled_low(s);
    int p1 = !(s->ctrl & 1) && !(low & (1u << 1));
    int p14 = !(s->ctrl & 2) && !(low & (1u << 14));
    int p16 = (s->ctrl & 4) && !(low & (1u << 16));
    int p17 = !(s->ctrl & 8) && !(low & (1u << 17));
    return (uint8_t)(0xC0 | (s->ctrl & 0x30) | (p1 ? 0 : 1) | (p14 ? 0 : 2) | (p16 ? 4 : 0) | (p17 ? 0 : 8));
}

void gamesim_init(gamesim_t *g)
{
    memset(g, 0, sizeof(*g));
}

void gamesim_write(gamesim_t *g)
{
    g->fired = g->now;
}

uint8_t gamesim_read(gamesim_t *g)
{
    uint8_t v = 0xF0;
    int i;
    for (i = 0; i < 4; i++) {
        /* no potentiometer: the one-shot never ends */
        if (!g->axis[i] || g->now - g->fired < g->axis[i])
            v |= (uint8_t)(1 << i);
        if (g->buttons & (1 << i))
            v &= (uint8_t)~(0x10 << i);
    }
    return v;
}
