/* lptpad.c - LPTPAD.EXE: console pads on the parallel port of 86Box, for testing PADPORT,
 * PADMAP, PADREAD and SNESKey without the hardware.
 *
 * 86Box: Settings, Ports, LPT1 device "Named Pipe", parallel cable "Unidirectional (8-bit) /
 * LapLink (4-bit)", pipe path the same name as here. 86Box sends every write of the data
 * register through the pipe; LPTPAD answers with the levels of the input pins 15, 13, 12,
 * 10 and 11 (LapLink cable: bits 0-4), computed by the pad model (tests/sim/lptsim.c).
 * The control lines do not go through the pipe: Genesis and Atari pads cannot be emulated.
 * The answer takes host time: give PADPORT devices the "sync" option and a long delay
 * ("snes, lpt1, 10, delay=300, sync"); 86Box then keeps the guest in step while it polls.
 *
 *   lptpad [-p PIPE] [-s STATEFILE] [-k] [-v] CONNECTION...
 *     CONNECTION  snes:PIN  nes:PIN  fourscore:PIN:PIN2  snesmt:PIN:PIN2  psx:PIN[:analog]
 *     -s FILE     pad state, re-read when it changes; lines "CONN[.PAD] BUTTONS [LX LY RX RY]",
 *                 BUTTONS = names joined with '+' (up down left right a b c x y z l r select start
 *                 mode l2 r2 l3 r3 cross circle square triangle) or '-'
 *     -k          host keyboard drives connection 1: arrows, Z X A S (B A Y X / cross circle
 *                 square triangle), Q W (L R), Space (select), Enter (start)
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sim/lptsim.h"

static lptsim_t g_sim;
static CRITICAL_SECTION g_lock;
static int g_verbose, g_keys;
static const char *g_state;
static FILETIME g_statetime;
static LARGE_INTEGER g_freq, g_t0;
static unsigned long g_writes, g_replies;

static const char *const g_names[LB_COUNT] = {
    "up", "down", "left", "right", "a", "b", "c", "x", "y", "z", "l", "r", "select", "start", "mode",
    "l2", "r2", "l3", "r3", "cross", "circle", "square", "triangle"
};

static uint64_t now_us(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (uint64_t)((t.QuadPart - g_t0.QuadPart) * 1000000.0 / (double)g_freq.QuadPart);
}

static uint32_t parse_buttons(char *s)
{
    uint32_t b = 0;
    char *t;
    int i;
    if (!strcmp(s, "-"))
        return 0;
    for (t = strtok(s, "+"); t; t = strtok(0, "+")) {
        for (i = 0; i < LB_COUNT; i++)
            if (!stricmp(t, g_names[i]))
                break;
        if (i == LB_COUNT)
            fprintf(stderr, "lptpad: unknown button %s\n", t);
        else
            b |= 1u << i;
    }
    return b;
}

static void read_state(void)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    char line[256];
    FILE *f;
    if (!g_state || !GetFileAttributesExA(g_state, GetFileExInfoStandard, &a))
        return;
    if (!CompareFileTime(&a.ftLastWriteTime, &g_statetime))
        return;
    g_statetime = a.ftLastWriteTime;
    f = fopen(g_state, "r");
    if (!f)
        return;
    while (fgets(line, sizeof(line), f)) {
        char conn[32], btn[200];
        int c, p = 1, lx = 128, ly = 128, rx = 128, ry = 128, n;
        n = sscanf(line, "%31s %199s %d %d %d %d", conn, btn, &lx, &ly, &rx, &ry);
        if (n < 2 || conn[0] == '#')
            continue;
        if (sscanf(conn, "%d.%d", &c, &p) < 1 || c < 1 || c > g_sim.nconn || p < 1 || p > 4)
            continue;
        EnterCriticalSection(&g_lock);
        {
            lspad_t *pad = &g_sim.conn[c - 1].pad[p - 1];
            pad->buttons = parse_buttons(btn);
            pad->lx = (uint8_t)lx;
            pad->ly = (uint8_t)ly;
            pad->rx = (uint8_t)rx;
            pad->ry = (uint8_t)ry;
        }
        LeaveCriticalSection(&g_lock);
        if (g_verbose)
            printf("state %d.%d = %s\n", c, p, btn);
    }
    fclose(f);
}

static void read_keys(void)
{
    static const struct { int vk, b1, b2; } map[] = {
        { VK_UP, LB_UP, LB_UP }, { VK_DOWN, LB_DOWN, LB_DOWN }, { VK_LEFT, LB_LEFT, LB_LEFT },
        { VK_RIGHT, LB_RIGHT, LB_RIGHT }, { 'Z', LB_B, LB_CROSS }, { 'X', LB_A, LB_CIRCLE },
        { 'A', LB_Y, LB_SQUARE }, { 'S', LB_X, LB_TRIANGLE }, { 'Q', LB_L, LB_L }, { 'W', LB_R, LB_R },
        { VK_SPACE, LB_SELECT, LB_SELECT }, { VK_RETURN, LB_START, LB_START }
    };
    uint32_t b = 0;
    int i, psx = g_sim.conn[0].kind == LS_PSX;
    for (i = 0; i < (int)(sizeof(map) / sizeof(map[0])); i++)
        if (GetAsyncKeyState(map[i].vk) & 0x8000)
            b |= 1u << (psx ? map[i].b2 : map[i].b1);
    EnterCriticalSection(&g_lock);
    g_sim.conn[0].pad[0].buttons = b;
    LeaveCriticalSection(&g_lock);
}

/* LapLink cable: bit 0 = pin 15, 1 = pin 13, 2 = pin 12, 3 = pin 10, 4 = pin 11 */
static uint8_t reply(void)
{
    uint8_t st = lptsim_read_status(&g_sim);
    return (uint8_t)(((st >> 3) & 0x1F) ^ 0x10);
}

static DWORD WINAPI serve(LPVOID arg)
{
    HANDLE h = (HANDLE)arg;
    uint8_t buf[256], out, last = 0xFF;
    DWORD n, w, i;
    for (;;) {
        if (!ReadFile(h, buf, sizeof(buf), &n, 0) || !n)
            break;
        EnterCriticalSection(&g_lock);
        for (i = 0; i < n; i++) {
            lptsim_set_time(&g_sim, now_us());
            lptsim_write_data(&g_sim, buf[i]);
        }
        out = reply();
        LeaveCriticalSection(&g_lock);
        g_writes += n;
        if (out != last) {
            WriteFile(h, &out, 1, &w, 0);
            last = out;
            g_replies++;
        }
    }
    return 0;
}

static int add_conn(char *spec)
{
    char *kind = strtok(spec, ":"), *a = strtok(0, ":"), *b = strtok(0, ":");
    int k, pin = a ? atoi(a) : 10, pin2 = 0, idx;
    if (!kind)
        return 0;
    if (!stricmp(kind, "snes")) k = LS_SNES;
    else if (!stricmp(kind, "nes")) k = LS_NES;
    else if (!stricmp(kind, "fourscore")) k = LS_FOURSCORE;
    else if (!stricmp(kind, "snesmt")) k = LS_SNESMT;
    else if (!stricmp(kind, "psx")) k = LS_PSX;
    else return 0;
    if ((k == LS_FOURSCORE || k == LS_SNESMT) && b)
        pin2 = atoi(b);
    idx = lptsim_attach(&g_sim, k, pin, pin2);
    if (idx < 0)
        return 0;
    if (k == LS_PSX && b && !stricmp(b, "analog")) {
        g_sim.conn[idx].pad[0].analog = 1;
        g_sim.conn[idx].pad[0].lx = g_sim.conn[idx].pad[0].ly = 128;
        g_sim.conn[idx].pad[0].rx = g_sim.conn[idx].pad[0].ry = 128;
    }
    printf("connection %d: %s on pin %d%s\n", idx + 1, kind, pin, pin2 ? " and a second line" : "");
    return 1;
}

int main(int argc, char **argv)
{
    char path[300];
    const char *pipe = "padport";
    HANDLE h;
    int i;

    lptsim_init(&g_sim);
    setvbuf(stdout, 0, _IONBF, 0);
    InitializeCriticalSection(&g_lock);
    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_t0);
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) pipe = argv[++i];
        else if (!strcmp(argv[i], "-s") && i + 1 < argc) g_state = argv[++i];
        else if (!strcmp(argv[i], "-k")) g_keys = 1;
        else if (!strcmp(argv[i], "-v")) g_verbose = 1;
        else if (!add_conn(argv[i])) {
            fprintf(stderr, "lptpad: bad connection %s\n", argv[i]);
            return 2;
        }
    }
    if (!g_sim.nconn) {
        fprintf(stderr, "usage: lptpad [-p pipe] [-s statefile] [-k] [-v] snes:10 psx:12:analog ...\n");
        return 2;
    }
    sprintf(path, "\\\\.\\pipe\\%s", pipe);
    for (;;) {
        h = CreateNamedPipeA(path, PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 4096, 4096,
                             0, 0);
        if (h == INVALID_HANDLE_VALUE) {
            fprintf(stderr, "lptpad: CreateNamedPipe %s failed (%lu)\n", path, GetLastError());
            return 1;
        }
        printf("waiting for 86Box on %s\n", path);
        if (ConnectNamedPipe(h, 0) || GetLastError() == ERROR_PIPE_CONNECTED) {
            HANDLE t;
            DWORD w;
            uint8_t out;
            printf("connected\n");
            EnterCriticalSection(&g_lock);
            out = reply();
            LeaveCriticalSection(&g_lock);
            WriteFile(h, &out, 1, &w, 0);
            t = CreateThread(0, 0, serve, h, 0, 0);
            while (WaitForSingleObject(t, 20) == WAIT_TIMEOUT) {
                read_state();
                if (g_keys)
                    read_keys();
                if (g_verbose) {
                    static DWORD last;
                    if (GetTickCount() - last > 2000) {
                        last = GetTickCount();
                        printf("%lu writes, %lu replies\n", g_writes, g_replies);
                    }
                }
            }
            CloseHandle(t);
            printf("disconnected\n");
        }
        CloseHandle(h);
    }
}
