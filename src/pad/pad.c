/* pad.c - PADPORT shared core: parallel port console pads, game port, configuration strings.
 *
 * Parallel port wiring (DB25 pin numbers) follows SNESKey 1.6x (circuits.ini) and, for the
 * PlayStation pad, DirectPad Pro:
 *
 *   SNES / NES / Four Score / MultiTap   clock 2 (D0), latch 3 (D1), power 4-9 (D2-D7),
 *                                        data 10, 12, 13, 15 or 11 (pads 1-5 in SNESKey order),
 *                                        MultiTap select 4 (D2)
 *   PlayStation                          command 2 (D0), attention 3 (D1), clock 4 (D2),
 *                                        power 5-9 (D3-D7), data 10 (or 11, 12, 13, 15)
 *   Genesis / Atari (DB9)                up 11, down 10, left 12, right 13, button A/B 15,
 *                                        button Start/C 1, select 14, power 2-4 (D0-D2)
 *
 * All levels below are pin levels: the status register reads pin 11 (BUSY) inverted and the
 * control register pins 1, 14 and 17 inverted; pad_pin_bit() describes each input pin.
 */
#include "pad.h"

/* about 1 us per ISA I/O read: read the status register of the port. "sync" devices always
   wait this way: an emulator that passes the port to another program (86Box named pipe)
   keeps emulated time in step with that program while the guest polls the status register. */
static void pad_wait(unsigned short port, unsigned n)
{
    while (n--)
        (void)PAD_IN(port + 1);
}
static unsigned char g_sync;
#ifndef PAD_DELAY
#define WAIT(port, us) pad_wait(port, us)
#else
#define WAIT(port, us) (g_sync ? pad_wait(port, us) : PAD_DELAY(us))
#endif

const char *const pad_type_names[PT_COUNT] = {
    "none", "keys", "api", "mouse", "gameport", "snes", "nes", "fourscore", "snesmt", "psx", "genesis", "atari"
};

const char *const pad_button_names[PB_COUNT] = {
    "up", "down", "left", "right", "a", "b", "c", "d", "x", "y", "z", "l", "r", "l2", "r2", "l3", "r3",
    "select", "start", "mode", "cross", "circle", "square", "triangle"
};

/* name, VK, set 1 scan code, extended */
const PADKEY pad_keys[] = {
    { "none", 0, 0, 0 },
    { "lbutton", 0x01, 0, 0 }, { "rbutton", 0x02, 0, 0 }, { "mbutton", 0x04, 0, 0 },
    { "esc", 0x1B, 0x01, 0 }, { "escape", 0x1B, 0x01, 0 },
    { "enter", 0x0D, 0x1C, 0 }, { "return", 0x0D, 0x1C, 0 },
    { "space", 0x20, 0x39, 0 }, { "backspace", 0x08, 0x0E, 0 }, { "tab", 0x09, 0x0F, 0 },
    { "ctrl", 0x11, 0x1D, 0 }, { "lctrl", 0x11, 0x1D, 0 }, { "rctrl", 0x11, 0x1D, 1 },
    { "shift", 0x10, 0x2A, 0 }, { "lshift", 0x10, 0x2A, 0 }, { "rshift", 0x10, 0x36, 0 },
    { "alt", 0x12, 0x38, 0 }, { "lalt", 0x12, 0x38, 0 }, { "ralt", 0x12, 0x38, 1 },
    { "capslock", 0x14, 0x3A, 0 }, { "numlock", 0x90, 0x45, 0 }, { "scrlock", 0x91, 0x46, 0 },
    { "pause", 0x13, 0x45, 0 }, { "prnscrn", 0x2C, 0x37, 1 },
    { "up", 0x26, 0x48, 1 }, { "down", 0x28, 0x50, 1 }, { "left", 0x25, 0x4B, 1 }, { "right", 0x27, 0x4D, 1 },
    { "insert", 0x2D, 0x52, 1 }, { "delete", 0x2E, 0x53, 1 }, { "home", 0x24, 0x47, 1 },
    { "end", 0x23, 0x4F, 1 }, { "pgup", 0x21, 0x49, 1 }, { "pgdn", 0x22, 0x51, 1 },
    { "num0", 0x60, 0x52, 0 }, { "num1", 0x61, 0x4F, 0 }, { "num2", 0x62, 0x50, 0 }, { "num3", 0x63, 0x51, 0 },
    { "num4", 0x64, 0x4B, 0 }, { "num5", 0x65, 0x4C, 0 }, { "num6", 0x66, 0x4D, 0 }, { "num7", 0x67, 0x47, 0 },
    { "num8", 0x68, 0x48, 0 }, { "num9", 0x69, 0x49, 0 }, { "num*", 0x6A, 0x37, 0 }, { "num+", 0x6B, 0x4E, 0 },
    { "num-", 0x6D, 0x4A, 0 }, { "num.", 0x6E, 0x53, 0 }, { "num/", 0x6F, 0x35, 1 }, { "numenter", 0x0D, 0x1C, 1 },
    { "f1", 0x70, 0x3B, 0 }, { "f2", 0x71, 0x3C, 0 }, { "f3", 0x72, 0x3D, 0 }, { "f4", 0x73, 0x3E, 0 },
    { "f5", 0x74, 0x3F, 0 }, { "f6", 0x75, 0x40, 0 }, { "f7", 0x76, 0x41, 0 }, { "f8", 0x77, 0x42, 0 },
    { "f9", 0x78, 0x43, 0 }, { "f10", 0x79, 0x44, 0 }, { "f11", 0x7A, 0x57, 0 }, { "f12", 0x7B, 0x58, 0 },
    { "comma", 0xBC, 0x33, 0 }, { ",", 0xBC, 0x33, 0 }, { "period", 0xBE, 0x34, 0 }, { ".", 0xBE, 0x34, 0 },
    { "slash", 0xBF, 0x35, 0 }, { "/", 0xBF, 0x35, 0 }, { "semicolon", 0xBA, 0x27, 0 }, { ";", 0xBA, 0x27, 0 },
    { "quote", 0xDE, 0x28, 0 }, { "'", 0xDE, 0x28, 0 }, { "grave", 0xC0, 0x29, 0 }, { "`", 0xC0, 0x29, 0 },
    { "minus", 0xBD, 0x0C, 0 }, { "-", 0xBD, 0x0C, 0 }, { "equals", 0xBB, 0x0D, 0 }, { "=", 0xBB, 0x0D, 0 },
    { "lbracket", 0xDB, 0x1A, 0 }, { "[", 0xDB, 0x1A, 0 }, { "rbracket", 0xDD, 0x1B, 0 }, { "]", 0xDD, 0x1B, 0 },
    { "backslash", 0xDC, 0x2B, 0 }, { "\\", 0xDC, 0x2B, 0 },
    { "1", 0x31, 0x02, 0 }, { "2", 0x32, 0x03, 0 }, { "3", 0x33, 0x04, 0 }, { "4", 0x34, 0x05, 0 },
    { "5", 0x35, 0x06, 0 }, { "6", 0x36, 0x07, 0 }, { "7", 0x37, 0x08, 0 }, { "8", 0x38, 0x09, 0 },
    { "9", 0x39, 0x0A, 0 }, { "0", 0x30, 0x0B, 0 },
    { "a", 0x41, 0x1E, 0 }, { "b", 0x42, 0x30, 0 }, { "c", 0x43, 0x2E, 0 }, { "d", 0x44, 0x20, 0 },
    { "e", 0x45, 0x12, 0 }, { "f", 0x46, 0x21, 0 }, { "g", 0x47, 0x22, 0 }, { "h", 0x48, 0x23, 0 },
    { "i", 0x49, 0x17, 0 }, { "j", 0x4A, 0x24, 0 }, { "k", 0x4B, 0x25, 0 }, { "l", 0x4C, 0x26, 0 },
    { "m", 0x4D, 0x32, 0 }, { "n", 0x4E, 0x31, 0 }, { "o", 0x4F, 0x18, 0 }, { "p", 0x50, 0x19, 0 },
    { "q", 0x51, 0x10, 0 }, { "r", 0x52, 0x13, 0 }, { "s", 0x53, 0x1F, 0 }, { "t", 0x54, 0x14, 0 },
    { "u", 0x55, 0x16, 0 }, { "v", 0x56, 0x2F, 0 }, { "w", 0x57, 0x11, 0 }, { "x", 0x58, 0x2D, 0 },
    { "y", 0x59, 0x15, 0 }, { "z", 0x5A, 0x2C, 0 },
    { 0, 0, 0, 0 }
};

/* ------------------------------------------------------------------ string helpers */

static int lc(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int is_sep(int c)
{
    return c == ',' || c == ' ' || c == '\t';
}

/* compares a token (s, len) with a lower case name */
static int tok_eq(const char PAD_FAR *s, int len, const char *name)
{
    int i;
    for (i = 0; i < len; i++)
        if (!name[i] || lc(s[i]) != name[i])
            return 0;
    return name[len] == 0;
}

/* next token: skips separators, returns its length (0 = end), *s = start */
static int next_tok(const char PAD_FAR **s)
{
    const char PAD_FAR *p = *s;
    int n = 0;
    while (*p && is_sep(*p))
        p++;
    *s = p;
    while (p[n] && !is_sep(p[n]) && p[n] != ';')
        n++;
    return n;
}

/* number: decimal, or hex with 0x prefix / h suffix (hex = 1 forces hex); -1 if invalid */
static long tok_num(const char PAD_FAR *s, int len, int hex)
{
    long v = 0;
    int i = 0, c;
    if (len > 2 && s[0] == '0' && lc(s[1]) == 'x') {
        hex = 1;
        i = 2;
    } else if (len > 1 && lc(s[len - 1]) == 'h') {
        hex = 1;
        len--;
    }
    if (i >= len)
        return -1;
    for (; i < len; i++) {
        c = lc(s[i]);
        if (c >= '0' && c <= '9')
            c -= '0';
        else if (hex && c >= 'a' && c <= 'f')
            c -= 'a' - 10;
        else
            return -1;
        v = v * (hex ? 16 : 10) + c;
        if (v > 0xFFFFL)
            return -1;
    }
    return v;
}

static int is_hex_tok(const char PAD_FAR *s, int len)
{
    return (len > 2 && s[0] == '0' && lc(s[1]) == 'x') || (len > 1 && lc(s[len - 1]) == 'h');
}

const PADKEY *pad_find_key(const char PAD_FAR *name, int len)
{
    const PADKEY *k;
    for (k = pad_keys; k->name; k++)
        if (tok_eq(name, len, k->name))
            return k;
    return 0;
}

const PADKEY *pad_key_by_vk(unsigned char vk)
{
    const PADKEY *k;
    for (k = pad_keys + 1; k->name; k++)
        if (k->vk == vk)
            return k;
    return 0;
}

/* ------------------------------------------------------------------ configuration */

static const unsigned char map_snes[] = { PB_B, PB_A, PB_Y, PB_X, PB_L, PB_R, PB_SELECT, PB_START };
static const unsigned char map_nes[] = { PB_A, PB_B, PB_SELECT, PB_START };
static const unsigned char map_psx[] = { PB_CROSS, PB_CIRCLE, PB_SQUARE, PB_TRIANGLE, PB_L, PB_R, PB_L2, PB_R2,
                                         PB_SELECT, PB_START, PB_L3, PB_R3 };
static const unsigned char map_gen[] = { PB_A, PB_B, PB_C, PB_X, PB_Y, PB_Z, PB_START, PB_MODE };
static const unsigned char map_atari[] = { PB_A, PB_B };
static const unsigned char map_game[] = { PB_A, PB_B, PB_C, PB_D };
static const unsigned char map_api[] = { PB_A, PB_B, PB_C, PB_D, PB_X, PB_Y, PB_Z, PB_L, PB_R, PB_L2, PB_R2,
                                         PB_L3, PB_R3, PB_SELECT, PB_START, PB_MODE };

static void set_map(PADCFG *c, const unsigned char *m, int n)
{
    int i;
    for (i = 0; i < n; i++)
        c->map[i] = m[i];
    c->nbtn = (unsigned char)n;
}

void pad_default_map(PADCFG *c)
{
    switch (c->type) {
    case PT_SNES: case PT_SNESMT: set_map(c, map_snes, sizeof(map_snes)); break;
    case PT_NES: case PT_FOURSCORE: set_map(c, map_nes, sizeof(map_nes)); break;
    case PT_PSX: set_map(c, map_psx, sizeof(map_psx)); break;
    case PT_GENESIS: set_map(c, map_gen, sizeof(map_gen)); break;
    case PT_ATARI: set_map(c, map_atari, sizeof(map_atari)); break;
    case PT_GAMEPORT:
        set_map(c, map_game, c->pin == 2 ? 4 : 2);
        break;
    case PT_API: set_map(c, map_api, sizeof(map_api)); break;
    case PT_KEYS: case PT_MOUSE: set_map(c, map_api, c->nkeys > 4 ? c->nkeys - 4 : 0); break;
    default: c->nbtn = 0; break;
    }
}

static const unsigned char default_keys[] = { 0x26, 0x28, 0x25, 0x27, 0x11, 0x12, 0x20, 0x10 };
/* mouse: no direction keys, buttons left, right, middle */
static const unsigned char default_mouse[] = { 0, 0, 0, 0, 0x01, 0x02, 0x04 };

int pad_parse(PADCFG *c, const char PAD_FAR *s)
{
    int len, i, nnum = 0;
    long v;
    const char PAD_FAR *p = s;

    for (i = 0; i < (int)sizeof(*c); i++)
        ((unsigned char *)c)[i] = 0;
    len = next_tok(&p);
    if (!len)
        return 0;
    for (i = 0; i < PT_COUNT; i++)
        if (tok_eq(p, len, pad_type_names[i]))
            break;
    if (i == PT_COUNT) {
        /* aliases */
        if (tok_eq(p, len, "playstation") || tok_eq(p, len, "ps1") || tok_eq(p, len, "dualshock"))
            i = PT_PSX;
        else if (tok_eq(p, len, "megadrive") || tok_eq(p, len, "genesis6") || tok_eq(p, len, "genesis3"))
            i = PT_GENESIS;
        else if (tok_eq(p, len, "2600") || tok_eq(p, len, "db9"))
            i = PT_ATARI;
        else if (tok_eq(p, len, "multitap"))
            i = PT_SNESMT;
        else if (tok_eq(p, len, "keyboard"))
            i = PT_KEYS;
        else if (tok_eq(p, len, "mice"))
            i = PT_MOUSE;
        else if (tok_eq(p, len, "joystick") || tok_eq(p, len, "analog"))
            i = PT_GAMEPORT;
        else
            return 0;
    }
    c->type = (unsigned char)i;
    c->lpt = 1;
    c->pin = 10;
    c->sub = 1;
    if (c->type == PT_GAMEPORT) {
        c->lpt = 0;
        c->port = 0x201;
        c->pin = 0;
    } else if (c->type == PT_GENESIS || c->type == PT_ATARI) {
        c->pin = 0;
    } else if (c->type == PT_KEYS) {
        c->lpt = 0;
        for (i = 0; i < (int)sizeof(default_keys); i++)
            c->keys[i] = default_keys[i];
        c->nkeys = sizeof(default_keys);
    } else if (c->type == PT_MOUSE) {
        c->lpt = 0;
        for (i = 0; i < (int)sizeof(default_mouse); i++)
            c->keys[i] = default_mouse[i];
        c->nkeys = sizeof(default_mouse);
    } else if (c->type < PT_GAMEPORT) {
        c->lpt = 0;
    }
    for (p += len; (len = next_tok(&p)) != 0; p += len) {
        if (*p == ';')
            break;
        if (len == 4 && tok_eq(p, 3, "lpt") && p[3] >= '1' && p[3] <= '3') {
            c->lpt = (unsigned char)(p[3] - '0');
            c->port = 0;
        } else if (len > 6 && tok_eq(p, 6, "delay=")) {
            v = tok_num(p + 6, len - 6, 0);
            if (v < 0 || v > 20000)
                return 0;
            c->delay = (unsigned short)v;
        } else if (tok_eq(p, len, "always")) {
            c->always = 1;
        } else if (tok_eq(p, len, "sync")) {
            c->sync = 1;
        } else if (c->type == PT_GAMEPORT && (tok_eq(p, len, "a") || tok_eq(p, len, "b") || tok_eq(p, len, "ab"))) {
            c->pin = (unsigned char)(len == 2 ? 2 : (lc(*p) == 'b'));
        } else if ((v = tok_num(p, len, 0)) >= 0 && !is_hex_tok(p, len) && v <= 17 && c->type != PT_GAMEPORT) {
            if (nnum == 0 && c->type != PT_GENESIS && c->type != PT_ATARI) {
                if (!pad_pin_bit((unsigned char)v, 0, 0, 0))
                    return 0;
                c->pin = (unsigned char)v;
            } else if (c->type == PT_FOURSCORE && v >= 1 && v <= 2) {
                c->sub = (unsigned char)v;
            } else if (c->type == PT_SNESMT && v >= 1 && v <= 4) {
                c->sub = (unsigned char)v;
            } else {
                return 0;
            }
            nnum++;
        } else if ((v = tok_num(p, len, 1)) >= 0x100) {
            c->port = (unsigned short)v;
            c->lpt = 0;
        } else {
            return 0;
        }
    }
    if (c->type == PT_SNESMT && nnum < 1) {
        /* MultiTap pads 1, 3 on pin 10 and 2, 4 on pin 12 (SNESKey circuits.ini) */
        c->pin = 10;
    }
    pad_default_map(c);
    return 1;
}

int pad_parse_buttons(PADCFG *c, const char PAD_FAR *s)
{
    unsigned char m[PAD_MAXBTN];
    int n = 0, len, i;
    const char PAD_FAR *p = s;
    for (; (len = next_tok(&p)) != 0; p += len) {
        if (*p == ';')
            break;
        if (n == PAD_MAXBTN)
            return 0;
        if (tok_eq(p, len, "l1")) {
            i = PB_L;
        } else if (tok_eq(p, len, "r1")) {
            i = PB_R;
        } else if (tok_eq(p, len, "fire")) {
            i = PB_A;
        } else if (tok_eq(p, len, "none")) {
            i = PB_NONE;
        } else {
            for (i = 0; i < PB_COUNT; i++)
                if (tok_eq(p, len, pad_button_names[i]))
                    break;
            if (i == PB_COUNT)
                return 0;
        }
        m[n++] = (unsigned char)i;
    }
    if (!n)
        return 0;
    for (i = 0; i < n; i++)
        c->map[i] = m[i];
    c->nbtn = (unsigned char)n;
    return n;
}

int pad_parse_keys(PADCFG *c, const char PAD_FAR *s)
{
    unsigned char k[4 + PAD_MAXBTN];
    int n = 0, len, i;
    const PADKEY *key;
    const char PAD_FAR *p = s;
    if (c->type == PT_MOUSE) {
        /* buttons only: the directions come from the mouse */
        k[0] = k[1] = k[2] = k[3] = 0;
        n = 4;
    }
    for (; (len = next_tok(&p)) != 0; p += len) {
        if (*p == ';')
            break;
        if (n == (int)sizeof(k))
            return 0;
        key = pad_find_key(p, len);
        if (!key)
            return 0;
        k[n++] = key->vk;
    }
    if (n < 4 || (c->type == PT_MOUSE && n == 4))
        return 0;
    for (i = 0; i < n; i++)
        c->keys[i] = k[i];
    c->nkeys = (unsigned char)n;
    if (c->type == PT_KEYS || c->type == PT_MOUSE)
        set_map(c, map_api, n - 4);
    return c->type == PT_MOUSE ? n - 4 : n;
}

void pad_read_mouse(const PADCFG *c, long x, long y, long w, long h, int (*down)(unsigned char vk), PADRAW *r)
{
    pad_read_keys(c, down, r);
    if (w < 2) w = 2;
    if (h < 2) h = 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > w - 1) x = w - 1;
    if (y > h - 1) y = h - 1;
    r->ax[0] = (unsigned short)(x * 65535L / (w - 1));
    r->ax[1] = (unsigned short)(y * 65535L / (h - 1));
    r->flags |= PRF_ANALOG;
}

void pad_read_keys(const PADCFG *c, int (*down)(unsigned char vk), PADRAW *r)
{
    static const unsigned char dirs[4] = { PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT };
    int i;
    r->bits = 0;
    r->ax[0] = r->ax[1] = r->ax[2] = r->ax[3] = 0;
    r->flags = PRF_PRESENT;
    r->id = 0;
    for (i = 0; i < c->nkeys && i < (int)sizeof(c->keys); i++)
        if (c->keys[i] && down(c->keys[i]))
            r->bits |= 1UL << (i < 4 ? dirs[i] : map_api[i - 4]);
}

static char *put(char *d, char *e, const char *s)
{
    while (*s && d < e)
        *d++ = *s++;
    return d;
}

static char *put_num(char *d, char *e, unsigned v, int hex)
{
    char t[6];
    int n = 0;
    do {
        t[n++] = "0123456789ABCDEF"[v % (hex ? 16 : 10)];
        v /= hex ? 16 : 10;
    } while (v && n < 5);
    while (n && d < e)
        *d++ = t[--n];
    return d;
}

void pad_describe(const PADCFG *c, char *buf, int size)
{
    static const char *const desc[PT_COUNT] = {
        "Not configured", "Keyboard", "Program controlled", "Mouse", "Game port joystick", "SNES pad", "NES pad",
        "NES Four Score pad", "SNES MultiTap pad", "PlayStation pad", "Genesis pad", "Atari joystick"
    };
    char *d = buf, *e = buf + size - 1;
    d = put(d, e, desc[c->type < PT_COUNT ? c->type : 0]);
    if (c->type == PT_FOURSCORE || c->type == PT_SNESMT) {
        d = put(d, e, " ");
        d = put_num(d, e, c->sub, 0);
    }
    if (c->type == PT_GAMEPORT) {
        d = put(d, e, c->pin == 2 ? " A+B" : c->pin ? " B" : " A");
    } else if (c->type >= PT_SNES) {
        d = put(d, e, " (");
        if (c->lpt) {
            d = put(d, e, "LPT");
            d = put_num(d, e, c->lpt, 0);
        } else {
            d = put_num(d, e, c->port, 1);
            d = put(d, e, "h");
        }
        if (c->type != PT_GENESIS && c->type != PT_ATARI) {
            d = put(d, e, " pin ");
            d = put_num(d, e, c->pin, 0);
        }
        d = put(d, e, ")");
    }
    *d = 0;
}

/* ------------------------------------------------------------------ parallel port */

int pad_pin_bit(unsigned char pin, unsigned char *reg, unsigned char *mask, unsigned char *inv)
{
    unsigned char r, m, i;
    switch (pin) {
    case 10: r = 1; m = 0x40; i = 0; break;      /* ACK */
    case 11: r = 1; m = 0x80; i = 0x80; break;   /* BUSY (read inverted) */
    case 12: r = 1; m = 0x20; i = 0; break;      /* PE */
    case 13: r = 1; m = 0x10; i = 0; break;      /* SELECT */
    case 15: r = 1; m = 0x08; i = 0; break;      /* ERROR */
    case 1:  r = 2; m = 0x01; i = 0x01; break;   /* STROBE (control, inverted) */
    case 14: r = 2; m = 0x02; i = 0x02; break;   /* AUTOFEED */
    case 16: r = 2; m = 0x04; i = 0; break;      /* INIT */
    case 17: r = 2; m = 0x08; i = 0x08; break;   /* SELECTIN */
    default: return 0;
    }
    if (reg) *reg = r;
    if (mask) *mask = m;
    if (inv) *inv = i;
    return 1;
}

/* level of the data pin: 1 = high */
#define PIN_HIGH(v) ((((v) ^ inv) & mask) != 0)

#define NES_CLOCK 0x01
#define NES_LATCH 0x02
#define NES_POWER 0xFC
#define PSX_CMD   0x01
#define PSX_ATT   0x02
#define PSX_CLK   0x04
#define PSX_POWER 0xF8

/* reads n bits of a NES/SNES shift register; bit i = 1 when the line was low (pressed) */
static unsigned long read_shift(const PADCFG *c, unsigned short port, int n, unsigned char power)
{
    unsigned char reg, mask, inv, v;
    unsigned d = c->delay ? c->delay : 6;
    unsigned long bits = 0;
    unsigned f;
    int i;

    pad_pin_bit(c->pin, &reg, &mask, &inv);
    PAD_IRQ_OFF(f);
    PAD_OUT(port, power | NES_CLOCK | NES_LATCH);
    WAIT(port, d * 2);
    PAD_OUT(port, power | NES_CLOCK);
    for (i = 0; i < n; i++) {
        WAIT(port, d);
        PAD_OUT(port, power);
        v = PAD_IN(port + reg);
        if (!PIN_HIGH(v))
            bits |= 1UL << i;
        WAIT(port, d);
        PAD_OUT(port, power | NES_CLOCK);
    }
    PAD_IRQ_ON(f);
    return bits;
}

/* SNES bit order: B Y Select Start Up Down Left Right A X L R */
static const unsigned char snes_order[12] = {
    PB_B, PB_Y, PB_SELECT, PB_START, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_A, PB_X, PB_L, PB_R
};
/* NES bit order: A B Select Start Up Down Left Right */
static const unsigned char nes_order[8] = {
    PB_A, PB_B, PB_SELECT, PB_START, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT
};

static unsigned long remap(unsigned long bits, const unsigned char *order, int n)
{
    unsigned long r = 0;
    int i;
    for (i = 0; i < n; i++)
        if (bits & (1UL << i))
            r |= 1UL << order[i];
    return r;
}

/* PSX: exchanges one byte (LSB first) with interrupts off; returns the byte read from the pad */
static unsigned char psx_byte(unsigned short port, unsigned char cmd, unsigned d,
                              unsigned char reg, unsigned char mask, unsigned char inv)
{
    unsigned char r = 0, o, v;
    unsigned f;
    int i;
    PAD_IRQ_OFF(f);
    for (i = 0; i < 8; i++, cmd >>= 1) {
        o = (unsigned char)(PSX_POWER | ((cmd & 1) ? PSX_CMD : 0));
        PAD_OUT(port, o);                 /* clock low, command bit */
        WAIT(port, d);
        v = PAD_IN(port + reg);
        if (PIN_HIGH(v))
            r |= (unsigned char)(1 << i);
        PAD_OUT(port, o | PSX_CLK);       /* clock high: pad samples the command bit */
        WAIT(port, d);
    }
    PAD_IRQ_ON(f);
    WAIT(port, d);                        /* time for the acknowledge pulse */
    return r;
}

static int read_psx(const PADCFG *c, unsigned short port, PADRAW *r)
{
    unsigned char reg, mask, inv, id, b[6];
    unsigned d = c->delay ? c->delay : 10;
    int n, i;

    pad_pin_bit(c->pin, &reg, &mask, &inv);
    PAD_OUT(port, PSX_POWER | PSX_CLK | PSX_ATT);
    WAIT(port, d * 2);
    PAD_OUT(port, PSX_POWER | PSX_CLK);   /* attention low: select the pad */
    WAIT(port, d * 2);
    psx_byte(port, 0x01, d, reg, mask, inv);
    id = psx_byte(port, 0x42, d, reg, mask, inv);
    i = psx_byte(port, 0x00, d, reg, mask, inv);
    n = (id & 0x0F) * 2;
    if (id == 0xFF || id == 0x00 || i != 0x5A || n < 2) {
        PAD_OUT(port, PSX_POWER | PSX_CLK | PSX_ATT);
        return 0;
    }
    if (n > 6)
        n = 6;
    for (i = 0; i < n; i++)
        b[i] = psx_byte(port, 0x00, d, reg, mask, inv);
    PAD_OUT(port, PSX_POWER | PSX_CLK | PSX_ATT);

    r->id = id;
    /* buttons, active low: Select L3 R3 Start Up Right Down Left / L2 R2 L1 R1 Tri Circle Cross Square */
    {
        static const unsigned char o[16] = {
            PB_SELECT, PB_L3, PB_R3, PB_START, PB_UP, PB_RIGHT, PB_DOWN, PB_LEFT,
            PB_L2, PB_R2, PB_L, PB_R, PB_TRIANGLE, PB_CIRCLE, PB_CROSS, PB_SQUARE
        };
        unsigned long raw = (unsigned long)(unsigned char)~b[0] | ((unsigned long)(unsigned char)~b[1] << 8);
        if ((id >> 4) == 0x4) /* digital pad: no L3/R3 */
            raw &= ~0x06UL;
        r->bits = remap(raw, o, 16);
    }
    if (n >= 6 && ((id >> 4) == 0x7 || (id >> 4) == 0x5)) {
        r->ax[0] = b[4];
        r->ax[1] = b[5];
        r->ax[2] = b[2];
        r->ax[3] = b[3];
        r->flags |= PRF_ANALOG | PRF_RIGHT;
    }
    return 1;
}

/* control register output for Genesis / Atari: INIT high, select (pin 14) high or low,
   pin 1 released so that it can be read */
#define CTL_SEL_HIGH 0x04
#define CTL_SEL_LOW  0x06

/* reads the six inputs: bit 0 up, 1 down, 2 left, 3 right, 4 pin 15, 5 pin 1; 1 = low (pressed) */
static unsigned char db9_inputs(unsigned short port)
{
    unsigned char s = PAD_IN(port + 1) ^ 0x80, k = PAD_IN(port + 2) ^ 0x0B, r = 0;
    if (!(s & 0x80)) r |= 0x01;   /* pin 11 */
    if (!(s & 0x40)) r |= 0x02;   /* pin 10 */
    if (!(s & 0x20)) r |= 0x04;   /* pin 12 */
    if (!(s & 0x10)) r |= 0x08;   /* pin 13 */
    if (!(s & 0x08)) r |= 0x10;   /* pin 15 */
    if (!(k & 0x01)) r |= 0x20;   /* pin 1 */
    return r;
}

static unsigned long db9_dirs(unsigned char v)
{
    unsigned long b = 0;
    if (v & 1) b |= 1UL << PB_UP;
    if (v & 2) b |= 1UL << PB_DOWN;
    if (v & 4) b |= 1UL << PB_LEFT;
    if (v & 8) b |= 1UL << PB_RIGHT;
    return b;
}

static int read_genesis(const PADCFG *c, unsigned short port, PADRAW *r)
{
    unsigned d = c->delay ? c->delay : 20;
    unsigned char v[8];
    unsigned f;
    int i;

    PAD_OUT(port, 0xFF);                  /* power */
    PAD_OUT(port + 2, CTL_SEL_HIGH);
    WAIT(port, d);
    PAD_IRQ_OFF(f);
    for (i = 0; i < 8; i++) {
        v[i] = db9_inputs(port);
        PAD_OUT(port + 2, (i & 1) ? CTL_SEL_HIGH : CTL_SEL_LOW);
        WAIT(port, d);
    }
    PAD_IRQ_ON(f);
    /* v[0] select high: up down left right B C; v[1] select low: up down 0 0 A Start */
    r->bits = db9_dirs(v[0]);
    if (v[0] & 0x10) r->bits |= 1UL << PB_B;
    if (v[0] & 0x20) r->bits |= 1UL << PB_C;
    if (v[1] & 0x10) r->bits |= 1UL << PB_A;
    if (v[1] & 0x20) r->bits |= 1UL << PB_START;
    /* a Genesis pad holds left and right low while select is low */
    if ((v[1] & 0x0C) != 0x0C)
        return 0;
    /* 6 button pad: the third low reads up, down, left and right low, the fourth high Z Y X Mode */
    if ((v[5] & 0x0F) == 0x0F && (v[3] & 0x0F) != 0x0F) {
        r->flags |= PRF_6BTN;
        if (v[6] & 1) r->bits |= 1UL << PB_Z;
        if (v[6] & 2) r->bits |= 1UL << PB_Y;
        if (v[6] & 4) r->bits |= 1UL << PB_X;
        if (v[6] & 8) r->bits |= 1UL << PB_MODE;
    }
    return 1;
}

static int read_atari(unsigned short port, PADRAW *r)
{
    unsigned char v;
    PAD_OUT(port, 0xFF);
    PAD_OUT(port + 2, CTL_SEL_HIGH);
    v = db9_inputs(port);
    r->bits = db9_dirs(v);
    if (v & 0x10) r->bits |= 1UL << PB_A;
    if (v & 0x20) r->bits |= 1UL << PB_B;
    return 1;   /* switches only: cannot tell whether a joystick is connected */
}

int pad_read_gameport(unsigned short port, unsigned char axes, unsigned short timeout, PADRAW *r)
{
    unsigned short cnt[4], n;
    unsigned char v, live, m;
    unsigned f;
    int i;

    for (i = 0; i < 4; i++)
        cnt[i] = 0;
    v = PAD_IN(port);
    r->bits = 0;
    if (!(v & 0x10)) r->bits |= 1UL << PB_A;
    if (!(v & 0x20)) r->bits |= 1UL << PB_B;
    if (!(v & 0x40)) r->bits |= 1UL << PB_C;
    if (!(v & 0x80)) r->bits |= 1UL << PB_D;
    PAD_IRQ_OFF(f);
    /* wait for the timers of the previous reading to run out */
    for (n = 0; n < timeout && (PAD_IN(port) & axes); n++)
        ;
    PAD_OUT(port, 0xFF);
    live = axes;
    for (n = 0; n < timeout && live; n++) {
        v = PAD_IN(port) & live;
        for (i = 0, m = 1; i < 4; i++, m <<= 1)
            if (v & m)
                cnt[i]++;
            else
                live &= (unsigned char)~m;
    }
    PAD_IRQ_ON(f);
    for (i = 0; i < 4; i++)
        r->ax[i] = (!(axes & (1 << i)) || (live & (1 << i))) ? 0 : (cnt[i] ? cnt[i] : 1);
    r->flags |= PRF_ANALOG;
    if (r->ax[0] && r->ax[1])
        r->flags |= PRF_PRESENT;
    if (r->ax[2] && r->ax[3])
        r->flags |= PRF_RIGHT;
    return (r->flags & (PRF_PRESENT | PRF_RIGHT)) != 0;
}

int pad_read(const PADCFG *c, PADRAW *r)
{
    unsigned short port = c->port;
    unsigned long b;
    int ok = 0;

    r->bits = 0;
    r->ax[0] = r->ax[1] = r->ax[2] = r->ax[3] = 0;
    r->flags = 0;
    r->id = 0;
    if (!port)
        return 0;
    g_sync = c->sync;
    switch (c->type) {
    case PT_SNES:
        /* 16 bits, then a 17th: official pads shift in low (pressed) after the 16th bit */
        b = read_shift(c, port, 17, NES_POWER);
        r->bits = remap(b, snes_order, 12);
        ok = (b & 0x10000UL) != 0;
        break;
    case PT_SNESMT:
        /* MultiTap: select (pin 4, D2) high for pads 1-2, low for pads 3-4 */
        b = read_shift(c, port, 17, (unsigned char)((c->sub <= 2) ? NES_POWER : (NES_POWER & ~0x04)));
        r->bits = remap(b, snes_order, 12);
        ok = (b & 0x10000UL) != 0;
        break;
    case PT_NES:
        b = read_shift(c, port, 9, NES_POWER);
        r->bits = remap(b, nes_order, 8);
        ok = (b & 0x100UL) != 0;
        break;
    case PT_FOURSCORE:
        /* 8 bits pad 1, 8 bits pad 2 (3 / 4 on the second line), 8 bits signature 0x08 or 0x04 */
        b = read_shift(c, port, 24, NES_POWER);
        r->bits = remap(c->sub == 2 ? (b >> 8) & 0xFF : b & 0xFF, nes_order, 8);
        b = (b >> 16) & 0xFF;
        ok = b == 0x08 || b == 0x04;
        break;
    case PT_PSX:
        ok = read_psx(c, port, r);
        break;
    case PT_GENESIS:
        ok = read_genesis(c, port, r);
        break;
    case PT_ATARI:
        ok = read_atari(port, r);
        break;
    case PT_GAMEPORT:
        ok = pad_read_gameport(port, (unsigned char)(c->pin == 2 ? 0x0F : c->pin ? 0x0C : 0x03), 5000, r);
        if (c->pin == 1) {
            /* stick B as X/Y, buttons C/D as 1/2 */
            r->ax[0] = r->ax[2];
            r->ax[1] = r->ax[3];
            r->ax[2] = r->ax[3] = 0;
            b = r->bits;
            r->bits = ((b >> PB_C) & 1UL) << PB_A | ((b >> PB_D) & 1UL) << PB_B;
            ok = (r->flags & PRF_RIGHT) != 0;
            r->flags = (unsigned char)((r->flags & ~(PRF_PRESENT | PRF_RIGHT)) | (ok ? PRF_PRESENT : 0));
        } else if (c->pin == 0) {
            r->flags &= ~PRF_RIGHT;
            ok = (r->flags & PRF_PRESENT) != 0;
        }
        break;
    default:
        return 0;
    }
    if (ok || c->always)
        r->flags |= PRF_PRESENT;
    else
        r->bits = 0;
    return (r->flags & PRF_PRESENT) != 0;
}

/* ------------------------------------------------------------------ joystick state */

static unsigned short scale8(unsigned short v)
{
    return (unsigned short)((v & 0xFF) * 257U);
}

/* game port count -> 0-65535 with the range seen so far */
static unsigned short scale_cal(PADCAL *cal, int i, unsigned short v)
{
    unsigned long span;
    if (!cal)
        return 32767;
    if (!(cal->valid & (1 << i))) {
        /* first reading: assume the stick is centred and the range is twice the count */
        cal->min[i] = (unsigned short)(v / 2);
        cal->max[i] = (unsigned short)(v + v / 2 + 1);
        cal->valid |= (unsigned char)(1 << i);
    }
    if (v < cal->min[i]) cal->min[i] = v;
    if (v > cal->max[i]) cal->max[i] = v;
    span = (unsigned long)(cal->max[i] - cal->min[i]);
    if (!span)
        return 32767;
    return (unsigned short)(((unsigned long)(v - cal->min[i]) * 65535UL) / span);
}

void pad_to_state(const PADCFG *c, const PADRAW *r, PADCAL *cal, PADSTATE *s)
{
    unsigned long b = r->bits;
    int i;

    s->present = (unsigned char)((r->flags & PRF_PRESENT) != 0);
    s->x = s->y = s->z = s->r = 32767;
    s->naxes = 2;
    s->buttons = 0;
    if (c->type == PT_GAMEPORT) {
        s->naxes = c->pin == 2 ? 4 : 2;
        if (r->ax[0]) s->x = scale_cal(cal, 0, r->ax[0]);
        if (r->ax[1]) s->y = scale_cal(cal, 1, r->ax[1]);
        if (c->pin == 2) {
            if (r->ax[2]) s->z = scale_cal(cal, 2, r->ax[2]);
            if (r->ax[3]) s->r = scale_cal(cal, 3, r->ax[3]);
        }
    } else if (c->type == PT_MOUSE) {
        s->x = r->ax[0];
        s->y = r->ax[1];
    } else if (r->flags & PRF_ANALOG) {
        s->x = scale8(r->ax[0]);
        s->y = scale8(r->ax[1]);
        if (r->flags & PRF_RIGHT) {
            s->z = scale8(r->ax[2]);
            s->r = scale8(r->ax[3]);
        }
    }
    if (c->type == PT_PSX)
        s->naxes = 4;
    if (c->type == PT_API) {
        /* set by a program: axes 0-65535 in ax[], joystick buttons in bits */
        s->x = r->ax[0];
        s->y = r->ax[1];
        s->z = r->ax[2];
        s->r = r->ax[3];
        s->naxes = 4;
        s->buttons = b;
        return;
    }
    /* digital directions override the stick */
    if (b & (1UL << PB_LEFT)) s->x = 0;
    else if (b & (1UL << PB_RIGHT)) s->x = 65535U;
    if (b & (1UL << PB_UP)) s->y = 0;
    else if (b & (1UL << PB_DOWN)) s->y = 65535U;
    for (i = 0; i < c->nbtn && i < PAD_MAXBTN; i++)
        if (c->map[i] != PB_NONE && (b & (1UL << c->map[i])))
            s->buttons |= 1UL << i;
}
