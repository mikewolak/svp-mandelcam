/*
 * tables.c -- sine and reciprocal tables, colour tables, palette and camera path of the SVP Mandelbrot camera
 * cartridge.  Project svp-mandelcam, Mike Wolak, EPROM Foundry Inc.
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * The values are integers computed once from double-precision expressions; the SSP program, the 68000 program and the
 * reference model all read these same integers (through gen/tables.inc, gen/demo.h and this module).
 */
#include <math.h>
#include "tables.h"

int16_t sin_tab[256];
int16_t recip_tab[256];
uint16_t cram[64];

static const double PI = 3.14159265358979323846;

/* Displayed colours 1..15 (palette line 1), 3 bits a channel, an island seen from above: deep blue far from the set
 * (sea), lighter blue and cyan (shallows), one pale sand colour, greens from light to dark up to the black interior.
 * qmap maps the escape count 0..30 to the colour 0..15. */
static const struct { int r, g, b; } pal15[16] = {
    { 0, 0, 0 }, { 0, 0, 2 }, { 0, 0, 3 }, { 0, 1, 4 }, { 0, 2, 5 }, { 0, 3, 6 }, { 0, 4, 7 }, { 1, 5, 7 },
    { 3, 6, 7 }, { 6, 6, 4 }, { 4, 6, 1 }, { 3, 5, 1 }, { 2, 5, 0 }, { 1, 4, 0 }, { 1, 3, 0 }, { 0, 2, 0 } };
static const unsigned char qmap[31] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 11, 11, 12, 12, 12, 13, 13, 13, 13, 14, 14, 14, 14, 14, 15, 15, 15, 15, 15 };

static uint16_t md_colour(int r, int g, int b) { return (uint16_t)((b << 9) | (g << 5) | (r << 1)); }

void tables_init(void)
{
    int i;
    for (i = 0; i < 256; i++) sin_tab[i] = (int16_t)lround(32767.0 * sin(2.0 * PI * i / 256.0));
    recip_tab[0] = 32767;
    for (i = 1; i < 256; i++) {
        long r = lround(32768.0 / i);
        recip_tab[i] = (int16_t)(r > 32767 ? 32767 : r);
    }
    for (i = 0; i < 64; i++) cram[i] = 0;
    for (i = 1; i <= 15; i++) cram[16 + i] = md_colour(pal15[i].r, pal15[i].g, pal15[i].b);   /* line 1: the window */
    cram[48 + 1] = md_colour(7, 7, 7);           /* line 3: sprite text */
}

unsigned quant(unsigned t) { return t <= 30 ? qmap[t] : 0; }

uint16_t qp_word(unsigned p, unsigned t)                  /* p = 0..3: QPp; 4, 5: QH0, QH1 */
{
    if (t > 30 || p > 5) return 0;
    if (p == 4) return (uint16_t)(quant(t) << 12 | quant(t) << 8);
    if (p == 5) return (uint16_t)(quant(t) << 4 | quant(t));
    return (uint16_t)(quant(t) << (12 - 4 * p));
}

/*
 * Camera path: 8 key frames, one every NPATH / 8 rows, periodic Catmull-Rom spline through each channel.
 * Channels: x, y (map texels, unwrapped), heading (256 = one turn, unwrapped), height H, horizon row.
 * Sequence: an orbit about (150, 128), the middle of the set, at radius 100 texels, heading to the middle; a full turn
 * on the move between keys 2 and 3, a swoop down to a low pass with the horizon in view (keys 3, 4), a pull up.
 */
#define NKEY 8
static const double key[NKEY + 1][5] = {
    {  50.0, 128.0,   0.0, 32000.0, -25.0 },    /* west, heading east */
    {  79.0,  57.0,  32.0, 30000.0, -30.0 },    /* north-west */
    { 150.0,  28.0,  64.0, 28000.0, -40.0 },    /* north; one turn to key 3 */
    { 230.0,  40.0, 352.0,  6000.0,   0.0 },    /* north-east, swoop down */
    { 250.0, 128.0, 384.0,  1800.0,  20.0 },    /* east, low pass, horizon in view */
    { 235.0, 215.0, 416.0, 12000.0, -20.0 },    /* south-east, pull up */
    { 150.0, 228.0, 448.0, 32000.0, -30.0 },    /* south */
    {  79.0, 199.0, 480.0, 32000.0, -25.0 },    /* south-west */
    {  50.0, 128.0, 512.0, 32000.0, -25.0 } };  /* = key 0, two turns later */

static double key_at(int i, int c)                 /* periodic continuation: one period adds (256 + 0, 0, 512) */
{
    double v;
    int p = 0;
    while (i < 0) { i += NKEY; p--; }
    while (i >= NKEY) { i -= NKEY; p++; }
    v = key[i][c];
    if (c == 2) v += 512.0 * p;
    return v;
}

void cam_path(unsigned frame, int16_t mb[MBOX_WORDS])
{
    double seg = (double)NPATH / NKEY, s = (frame % NPATH) / seg, t, v[5];
    int i = (int)s, c;
    t = s - i;
    for (c = 0; c < 5; c++) {
        double p0 = key_at(i - 1, c), p1 = key_at(i, c), p2 = key_at(i + 1, c), p3 = key_at(i + 2, c);
        v[c] = 0.5 * (2.0 * p1 + (-p0 + p2) * t + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t * t
                      + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t * t * t);
    }
    if (v[3] < 1500.0) v[3] = 1500.0;
    if (v[3] > 32767.0) v[3] = 32767.0;
    if (v[4] < -120.0) v[4] = -120.0;
    if (v[4] > 40.0) v[4] = 40.0;
    mb[MB_CX] = (int16_t)(uint16_t)((long)lround(v[0] * 256.0) & 0xFFFF);
    mb[MB_CY] = (int16_t)(uint16_t)((long)lround(v[1] * 256.0) & 0xFFFF);
    mb[MB_ANG] = (int16_t)((long)lround(v[2]) & 0xFF);
    mb[MB_HGT] = (int16_t)lround(v[3]);
    mb[MB_HOR] = (int16_t)lround(v[4]);
}
