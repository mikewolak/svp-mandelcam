/*
 * dramcmp.c -- compares two SVP DRAM images (128 KB, big-endian words) word by word and names the location of each
 * difference in the layout of the SVP Mandelbrot camera cartridge: frame area (row, buffer 0/1, word),
 * mailbox, Mandelbrot map (pixel pair), other.
 * Project svp-mandelcam, Mike Wolak, EPROM Foundry Inc.
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cli.h"
#include "tables.h"

static void help(void)
{
    printf("Usage: %s [OPTION]... EXPECTED ACTUAL\n", cli_prog);
    printf("Compare two 128 KB SVP DRAM images word by word.\n");
    printf("Default: all 65536 words; report the number of differing words and the first 8.\n\n");
    printf("Region:\n");
    printf("  -b B           only frame buffer B (0 or 1): rows 0-95, words 32B..32B+31\n");
    printf("  -m             only the Mandelbrot map, words 0x8000-0xFFFF\n\n");
    printf("Output:\n");
    printf("  -n N           list at most N differing words (default 8)\n");
    printf("  -q             print nothing but errors\n");
    printf("  -h, --help     display this help and exit\n");
    printf("  -V, --version  output version information and exit\n\n");
    printf("Standard output receives the result line; the list of differences goes to\nstandard error.\n\n");
    printf("Exit status:\n");
    printf("  0  the images are equal in the region\n  1  invalid command line\n  2  a file cannot be read\n");
    printf("  3  the images differ\n\n");
    printf("Report bugs to: mike@epromfoundry.com\n");
}

static void load(const char *name, uint16_t *w)
{
    static unsigned char b[2 * DRAM_WORDS];
    size_t n, i;
    FILE *f = fopen(name, "rb");
    if (!f) cli_error(2, "%s: %s", name, strerror(errno));
    n = fread(b, 1, sizeof b, f);
    fclose(f);
    if (n != sizeof b) cli_error(2, "%s: not a 131072-byte DRAM image", name);
    for (i = 0; i < DRAM_WORDS; i++) w[i] = (uint16_t)(b[2 * i] << 8 | b[2 * i + 1]);
}

static int in_region(unsigned a, int buf, int map)
{
    if (map) return a >= MAP_BASE;
    if (buf >= 0) return a < FB_ROWS * FB_STRIDE && (a % FB_STRIDE) / 32 == (unsigned)buf;
    return 1;
}

static void where(unsigned a, char *s, size_t n)
{
    if (a < FB_ROWS * FB_STRIDE && a % FB_STRIDE < 64)
        snprintf(s, n, "frame row %u, buffer %u, word %u", a / FB_STRIDE, (a % FB_STRIDE) / 32, a % 32);
    else if (a >= MBOX_BASE && a < MBOX_BASE + MBOX_WORDS)
        snprintf(s, n, "mailbox word %u", a - MBOX_BASE);
    else if (a >= MAP_BASE)
        snprintf(s, n, "map pixels (%u, %u) and (%u, %u)", (a - MAP_BASE) >> 8, a & 255, ((a - MAP_BASE) >> 8) + 128,
                 a & 255);
    else
        snprintf(s, n, "outside the cartridge's areas");
}

int main(int argc, char **argv)
{
    static uint16_t e[DRAM_WORDS], g[DRAM_WORDS];
    long lim = 8;
    unsigned i, diff = 0, words = 0;
    long bv = -1;
    int ch, quiet = 0, map = 0;
    cli_begin(argc, argv, "dramcmp", help, NULL);
    opterr = 0;
    while ((ch = getopt(argc, argv, ":n:b:mqhV")) != -1) {
        switch (ch) {
        case 'n': if (!cli_number(optarg, &lim) || lim < 0) cli_usage("invalid count '%s'", optarg); break;
        case 'b': if (!cli_number(optarg, &bv) || bv < 0 || bv > 1) cli_usage("invalid buffer '%s'", optarg); break;
        case 'm': map = 1; break;
        case 'q': quiet = 1; break;
        case 'h': cli_help(); break;
        case 'V': cli_version(); break;
        case ':': cli_bad_option(optopt, 1); break;
        default: cli_bad_option(optopt, 0); break;
        }
    }
    if (argc - optind < 2) cli_usage(argc - optind ? "missing operand after '%s'" : "missing operand", argv[optind]);
    if (argc - optind > 2) cli_usage("extra operand '%s'", argv[optind + 2]);
    if (map && bv >= 0) cli_usage("options -b and -m are mutually exclusive");
    load(argv[optind], e);
    load(argv[optind + 1], g);
    for (i = 0; i < DRAM_WORDS; i++) {
        if (!in_region(i, (int)bv, map)) continue;
        words++;
        if (e[i] != g[i]) {
            if ((long)diff < lim && !quiet) {
                char s[96];
                where(i, s, sizeof s);
                fprintf(stderr, "%s: word 0x%04X (%s): expected %04X, actual %04X\n", cli_prog, i, s, e[i], g[i]);
            }
            diff++;
        }
    }
    if (!quiet) printf("%s %s: %u of %u words differ\n", argv[optind], argv[optind + 1], diff, words);
    return diff ? 3 : 0;
}
