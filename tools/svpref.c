/*
 * svpref.c -- bit-exact reference model of the SSP program of the SVP Mandelbrot camera cartridge (cart/demo.s).
 * Project svp-mandelcam, Mike Wolak, EPROM Foundry Inc.
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Works on an image of the 64 K-word SVP DRAM (128 KB, big-endian words, word w at byte 2w; the format written by
 * ssp16sim -o).  Steps, applied in this order:
 *   -m     command 1: the 256 x 256 Mandelbrot map at words 0x8000-0xFFFF
 *   -w N   the 68000's part of a camera frame: camera-path row N to the mailbox at words 0x3000-0x3004
 *   -k K   camera command K (K >= 2): frame buffer K & 1 (words 32 (K & 1) .. 32 (K & 1) + 31 of rows 0-95) from the
 *          map and the mailbox
 *
 * Arithmetic as the SSP performs it: P = 2 X Y (signed 16 x 16, 32-bit), A 32-bit; hi(v) is bits 31..16.
 *
 * Mandelbrot (4.12 fixed point): map word 0x8000 + 256 xc + y (xc 0..127, y 0..255) holds pixel (xc, y) in bits 15..8
 * and pixel (xc + 128, y) in bits 7..0; c = (-8192 + 40 x, -5120 + 40 y).  z = c; for i = 1..30: a = 2 zx zx + 2 zy zy
 * (mod 2^32); |z|^2 >= 4 when a - 0x08000000 has bit 31 clear: colour i.  Otherwise, below i = 30, zx' = hi((a - 4 zy
 * zy) << 3) + cx, zy' = hi(2 zx zy << 4) + cy.  No escape in 30 tests: colour 0.
 *
 * Camera (per window row j = 0..95, d = j - horizon):
 *   d <= 0: the 32 words of the row are 0
 *   P = 2 H RECIP[d]; z = hi(P); ds = hi(P >> 1) (8.8 texels a pixel)
 *   du = hi(2 ds SIN[a + 128]), dv = hi(2 ds SIN[a + 64])
 *   u = x + hi(2 ds SIN[a] << 6) + hi(2 z SIN[a + 64] << 4) - du
 *   v = y + hi(2 z SIN[a] << 4) - hi(2 ds SIN[a + 64] << 6) - dv          (all 16-bit, wrapping)
 *   rows 0..47: u -= du, v -= dv, then du, dv doubled and each sample taken for two pixels (pixels 2i, 2i + 1)
 *   pixel i = 0..127: u += du, v += dv; col = u >> 8, row = v >> 8; texel = byte (col >= 128 ? low : high) of map word
 *   0x8000 + 256 (col & 127) + row; pixel colour = Q(texel), the escape count quantised to 15 colours
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cli.h"
#include "tables.h"

static uint16_t dram[DRAM_WORDS];

static void help(void)
{
    printf("Usage: %s [OPTION]... -o OUT\n", cli_prog);
    printf("  or:  %s [OPTION]... -p MAP.PPM\n", cli_prog);
    printf("Bit-exact reference model of the SSP program of the SVP Mandelbrot camera\ncartridge.\n");
    printf("Reads a 128 KB SVP DRAM image (big-endian words; zero when -i is not given),\n");
    printf("applies the selected steps in the order -m, -w, -k, and writes the image.\n\n");
    printf("Files:\n");
    printf("  -i FILE        input DRAM image\n");
    printf("  -o FILE        output DRAM image\n");
    printf("  -p FILE        the map as displayed, 512 x 512 binary PPM (2 x 2 pixels a\n");
    printf("                 texel, the 15 colours of palette line 1, black for 0)\n\n");
    printf("Steps:\n");
    printf("  -m             command 1: Mandelbrot map, words 0x8000-0xFFFF\n");
    printf("  -w N           camera-path row N (0..%d) to the mailbox, words 0x3000-0x3004\n", NPATH - 1);
    printf("  -k K           camera command K (2..65535): buffer K & 1 from the map\n\n");
    printf("Messages:\n");
    printf("  -q             print nothing but errors\n");
    printf("  -h, --help     display this help and exit\n");
    printf("  -V, --version  output version information and exit\n\n");
    printf("Standard output receives one result line; diagnostics go to standard error.\n\n");
    printf("Exit status:\n");
    printf("  0  success\n  1  invalid command line\n  2  a file cannot be read or written\n");
    printf("  3  the input is outside the program's range (map texel above 30, d above 255)\n\n");
    printf("Report bugs to: mike@epromfoundry.com\n");
}

static int32_t mul2(int16_t x, int16_t y) { return (int32_t)x * y * 2; }
static int16_t hi(uint32_t a) { return (int16_t)(uint16_t)(a >> 16); }

static unsigned mandel_pixel(int16_t cx, int16_t cy)
{
    int16_t zx = cx, zy = cy;
    unsigned i;
    for (i = 1; i <= MAN_ITER; i++) {
        uint32_t a = (uint32_t)mul2(zx, zx) + (uint32_t)mul2(zy, zy);
        int16_t nzx;
        if (!((a - 0x08000000u) & 0x80000000u)) return i;
        if (i == MAN_ITER) break;
        a -= 2u * (uint32_t)mul2(zy, zy);
        nzx = (int16_t)(uint16_t)((uint16_t)hi(a << 3) + (uint16_t)cx);
        zy = (int16_t)(uint16_t)((uint16_t)hi((uint32_t)mul2(zx, zy) << 4) + (uint16_t)cy);
        zx = nzx;
    }
    return 0;
}

static void mandel(void)
{
    unsigned xc, y;
    for (xc = 0; xc < 128; xc++)
        for (y = 0; y < 256; y++) {
            int16_t cx0 = (int16_t)(MAN_CX0 + MAN_STEP * (int)xc), cy = (int16_t)(MAN_CY0 + MAN_STEP * (int)y);
            int16_t cx1 = (int16_t)(cx0 + MAN_HALF);
            dram[MAP_BASE + 256 * xc + y] = (uint16_t)(mandel_pixel(cx0, cy) << 8 | mandel_pixel(cx1, cy));
        }
}

static void camera(unsigned k)
{
    unsigned bufoff = (k & 1u) * 32u, j, i;
    int16_t cx = (int16_t)dram[MBOX_BASE + MB_CX], cy = (int16_t)dram[MBOX_BASE + MB_CY];
    unsigned ang = dram[MBOX_BASE + MB_ANG] & 0xFFu;
    int16_t h = (int16_t)dram[MBOX_BASE + MB_HGT], hor = (int16_t)dram[MBOX_BASE + MB_HOR];
    int16_t s = sin_tab[ang], c = sin_tab[(ang + 64u) & 255u], ns = sin_tab[(ang + 128u) & 255u];
    for (j = 0; j < FB_ROWS; j++) {
        unsigned rowb = j * FB_STRIDE + bufoff;
        int16_t d = (int16_t)(uint16_t)(j - (uint16_t)hor);
        uint32_t p;
        int16_t z, ds, du, dv;
        uint16_t u, v;
        unsigned tex[128];
        if (d <= 0) {
            for (i = 0; i < 32; i++) dram[rowb + i] = 0;
            continue;
        }
        if (d > 255) cli_error(3, "row %u: d = %d is above 255", j, d);
        p = (uint32_t)mul2(h, recip_tab[d]);
        z = hi(p);
        ds = hi((uint32_t)((int32_t)p >> 1));
        du = hi((uint32_t)mul2(ds, ns));
        dv = hi((uint32_t)mul2(ds, c));
        u = (uint16_t)((uint16_t)cx + (uint16_t)hi((uint32_t)mul2(ds, s) << 6) + (uint16_t)hi((uint32_t)mul2(z, c) << 4));
        v = (uint16_t)((uint16_t)cy + (uint16_t)hi((uint32_t)mul2(z, s) << 4) - (uint16_t)hi((uint32_t)mul2(ds, c) << 6));
        u = (uint16_t)(u - (uint16_t)du);
        v = (uint16_t)(v - (uint16_t)dv);
        if (j < HALF_ROWS) {                /* far half: samples two pixels wide */
            u = (uint16_t)(u - (uint16_t)du);
            v = (uint16_t)(v - (uint16_t)dv);
            du = (int16_t)(uint16_t)((uint16_t)du + (uint16_t)du);
            dv = (int16_t)(uint16_t)((uint16_t)dv + (uint16_t)dv);
        }
        for (i = 0; i < 128; i++) {
            uint16_t w;
            if (j < HALF_ROWS && (i & 1u)) { tex[i] = tex[i - 1]; continue; }
            u = (uint16_t)(u + (uint16_t)du);
            v = (uint16_t)(v + (uint16_t)dv);
            w = dram[MAP_BASE + (u & 0x7F00u) + (v >> 8)];
            tex[i] = (u & 0x8000u) ? (w & 0xFFu) : (w >> 8);
            if (tex[i] > 30) cli_error(3, "map word 0x%04X: texel %u is above 30", MAP_BASE + (u & 0x7F00u) + (v >> 8),
                                       tex[i]);
        }
        for (i = 0; i < 32; i++) {
            unsigned q, wa = 0;
            for (q = 0; q < 4; q++) wa |= quant(tex[4 * i + q]) << (12 - 4 * q);
            dram[rowb + i] = (uint16_t)wa;
        }
    }
}

static void load(const char *name)
{
    unsigned char b[2 * DRAM_WORDS];
    size_t n, i;
    FILE *f = fopen(name, "rb");
    if (!f) cli_error(2, "%s: %s", name, strerror(errno));
    n = fread(b, 1, sizeof b, f);
    fclose(f);
    if (n != sizeof b) cli_error(2, "%s: not a 131072-byte DRAM image", name);
    for (i = 0; i < DRAM_WORDS; i++) dram[i] = (uint16_t)(b[2 * i] << 8 | b[2 * i + 1]);
}

static void save_map_ppm(const char *name)    /* map as displayed: Q(value), palette line 1 of cram[], 2 x 2 pixels */
{
    unsigned x, y;
    FILE *f = fopen(name, "wb");
    if (!f) cli_error(2, "%s: %s", name, strerror(errno));
    fprintf(f, "P6\n512 512\n255\n");
    for (y = 0; y < 512; y++)
        for (x = 0; x < 512; x++) {
            unsigned c = x / 2, r = y / 2, w = dram[MAP_BASE + 256 * (c & 127) + r];
            unsigned q = quant(c & 128 ? (w & 0xFF) : (w >> 8)), col = q ? cram[16 + q] : 0;
            fputc((int)(((col >> 1) & 7) * 255 / 7), f);
            fputc((int)(((col >> 5) & 7) * 255 / 7), f);
            fputc((int)(((col >> 9) & 7) * 255 / 7), f);
        }
    if (ferror(f) || fclose(f)) cli_error(2, "%s: write error", name);
}

static void save(const char *name)
{
    size_t i;
    FILE *f = fopen(name, "wb");
    if (!f) cli_error(2, "%s: %s", name, strerror(errno));
    for (i = 0; i < DRAM_WORDS; i++) { fputc(dram[i] >> 8, f); fputc(dram[i] & 0xFF, f); }
    if (ferror(f) || fclose(f)) cli_error(2, "%s: write error", name);
}

int main(int argc, char **argv)
{
    const char *in = NULL, *out = NULL, *ppm = NULL;
    long w = -1, k = -1;
    int ch, m = 0, quiet = 0;
    cli_begin(argc, argv, "svpref", help, NULL);
    opterr = 0;
    while ((ch = getopt(argc, argv, ":i:o:p:mw:k:qhV")) != -1) {
        switch (ch) {
        case 'i': in = optarg; break;
        case 'o': out = optarg; break;
        case 'p': ppm = optarg; break;
        case 'm': m = 1; break;
        case 'w': if (!cli_number(optarg, &w) || w < 0 || w >= NPATH) cli_usage("invalid path row '%s'", optarg); break;
        case 'k': if (!cli_number(optarg, &k) || k < 2 || k > 0xFFFF) cli_usage("invalid command '%s'", optarg); break;
        case 'q': quiet = 1; break;
        case 'h': cli_help(); break;
        case 'V': cli_version(); break;
        case ':': cli_bad_option(optopt, 1); break;
        default: cli_bad_option(optopt, 0); break;
        }
    }
    if (optind < argc) cli_usage("extra operand '%s'", argv[optind]);
    if (!out && !ppm) cli_usage("option -o or -p is required");
    tables_init();
    if (in) load(in);
    if (m) mandel();
    if (w >= 0) {
        int16_t mb[MBOX_WORDS];
        unsigned i;
        cam_path((unsigned)w, mb);
        for (i = 0; i < MBOX_WORDS; i++) dram[MBOX_BASE + i] = (uint16_t)mb[i];
    }
    if (k >= 0) camera((unsigned)k);
    if (ppm) save_map_ppm(ppm);
    if (!out) { if (!quiet) printf("%s: map image written\n", ppm); return 0; }
    save(out);
    if (!quiet) printf("%s: %s%s%s written\n", out, m ? "map" : "", w >= 0 ? (m ? ", mailbox" : "mailbox") : "",
                       k >= 0 ? ((m || w >= 0) ? ", frame" : "frame") : "");
    return 0;
}
