/*
 * tables.h -- constants and tables shared by the generator (mkdemo), the reference model (svpref) and, through the
 * generated files, the SSP program (cart/demo.s) and the 68000 program (cart/main.c).
 * Project svp-mandelcam, Mike Wolak, EPROM Foundry Inc.
 * SPDX-License-Identifier: GPL-3.0-only
 */
#ifndef TABLES_H
#define TABLES_H

#include <stdint.h>

/* SVP DRAM, word offsets from SSP word address 0x180000 (68000 byte address 0x300000 + 2 * offset). */
#define DRAM_WORDS    0x10000u
#define MAP_BASE      0x8000u      /* Mandelbrot map: words 0x8000-0xFFFF (SSP 0x188000-0x18FFFF) */
#define MBOX_BASE     0x3000u      /* camera mailbox: 5 words (SSP 0x183000, 68000 0x306000) */
#define MBOX_WORDS    5u
#define FB_ROWS       96u          /* frame area: rows 0-95 of 128 words; buffer 0 at word 0, buffer 1 at word 32 */
#define FB_STRIDE     128u
#define HALF_ROWS     48u          /* window rows 0..47 are sampled two pixels wide */

/* Mandelbrot: 4.12 fixed point, pixel step 40 / 4096 = 2.5 / 256 on both axes. */
#define MAN_W         256
#define MAN_H         256
#define MAN_CX0       (-8192)      /* -2.0 */
#define MAN_CY0       (-5120)      /* -1.25 */
#define MAN_STEP      40
#define MAN_HALF      (128 * MAN_STEP)
#define MAN_ITER      30

/* Camera path: one row a vertical blank (60 Hz) of the scripted flight; mailbox word order. */
#define NPATH         1200
enum { MB_CX, MB_CY, MB_ANG, MB_HGT, MB_HOR };

/* IRAM colour tables (32 words each, t = 0..30, word 31: 0): QH0[t] = Q(t) << 12 | Q(t) << 8 and QH1[t] = Q(t) << 4 |
 * Q(t) from QH_BASE (two-pixel samples), then QPp[t] = Q(t) << (12 - 4p) for p = 0..3 from QP_BASE. */
#define QH_BASE       0x0340u
#define QP_BASE       0x0380u

/* SSP program memory: SIN and RECIP tables, the stored image of the IRAM program (copied to IRAM at start-up). */
#define SIN_BASE      0x7000u
#define RECIP_BASE    0x7100u
#define IRAM_IMG      0x7200u
#define IRAM_MAX      1024u        /* IRAM: program words 0x0000-0x03FF */

extern int16_t sin_tab[256];       /* round(32767 sin(2 pi i / 256)), Q15 */
extern int16_t recip_tab[256];     /* [0] = 32767 (not used), [d] = min(32767, round(32768 / d)) */
extern uint16_t cram[64];          /* CRAM image: palette lines 0..3 (9-bit colour, 0000BBB0GGG0RRR0) */

void tables_init(void);
unsigned quant(unsigned t);        /* displayed colour 0..15 of escape count t = 0..30 (0: interior, backdrop) */
uint16_t qp_word(unsigned p, unsigned t);
void cam_path(unsigned frame, int16_t mb[MBOX_WORDS]);

#endif
