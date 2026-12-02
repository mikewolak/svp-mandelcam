; iram.s -- the part of the SSP program of the SVP Mandelbrot camera cartridge that executes from the SSP's internal
; program RAM (IRAM, program words 0x0000-0x03FF).  Project svp-mandelcam, Mike Wolak, EPROM Foundry Inc.
; SPDX-License-Identifier: GPL-3.0-only
;
; Assembled on its own at word 0 (gen/iram.raw); the image is stored in the cartridge ROM at word IRAM_IMG
; (gen/iram.inc) and copied to IRAM by the start-up code of cart/demo.s through PM4 (PM address 0x1C8000, mode
; 0x081C; svpdoc.txt section 3), which then jumps to word 0.  Every instruction executed after start-up is here;
; the ROM is read only as data (SIN and RECIP, through "ld d, (A)").
;
; Command 1: the 256 x 256 Mandelbrot set (4.12 fixed point, at most 30 iterations, colour = iterations to escape
; 1..30, 0 inside) to the map at DRAM words 0x188000-0x18FFFF: word 0x188000 + 256 xc + y holds pixel (xc, y) in
; bits 15..8 and pixel (xc + 128, y) in bits 7..0 (xc 0..127, y 0..255).
; Command k >= 2: one camera frame of 128 x 96 pixels from the map (perspective floor, rotation and zoom), camera
; parameters from the mailbox at DRAM words 0x183000-0x183004 (x, y 8.8 texels; heading 0..255; height H; horizon
; row), into buffer k & 1: words 32 (k & 1) .. 32 (k & 1) + 31 of DRAM rows 0..95 (128 words each, from 0x180000),
; 4 bpp, left pixel in bits 15..12.  Pixel colour = the escape count quantised to 15 colours (IRAM colour tables;
; texel 0, the interior, is colour 0: backdrop).  Window rows 0..47 are sampled two pixels wide.
; Arithmetic: tools/svpref.c (bit-exact reference model).  Table addresses: gen/addr.inc from tools/mkdemo.c.
;
; Handshake (svpdoc.txt 2.2.1, 2.2.4): the 68000 writes k (1..0xFFFF) to XST (0xA15000); PM0 bit 1 reports the
; write; the SSP executes command k and writes k back to XST, which sets bit 0 of 0xA15004.
;
; Instruction subset: the MiSTer SSP160x core's (conditions always, z, n; mod shr, shl, neg, abs).  ST stays 0.
; Z is tested only where the low word of A is 0.  Multiplier: P = 2 X Y (signed); "ld A, P" loads all 32 bits.
;
; DRAM access through PM4 (svpdoc.txt 2.2.7): PMC address word, then mode word, then a blind access programs PM4
; for reading (ld -, PM4) or writing (ld PM4, -); read and write programming are kept separately.
        .include "common.inc"
        .include "addr.inc"

; ---------------------------------------------------------------- window-row pixel (8 a loop iteration)
; u += du, v += dv; column half (u bit 15) selects the byte of map word 0x8000 | (u & 0x7F00) | (v >> 8).
; v is held biased by 0x8000 (RAM0[V] = v + 0x8000): with X = v + 0x8000 and Y = 0x0080, P = 256 (v - 0x8000) as a
; signed product, hi(P) = (v >> 8) - 128 for every v, so (u & 0x7F00) + 0x8080 + P has the map word address in its
; high word (the low word of P causes no carry: the low word of the other operand is 0).  Y = 0x0080 throughout.
;
; Map read: PMC address and mode MODE_RD, blind read (the memory controller fetches the word), read.  MODE_RD has the
; custom increment (mode bits 13..11 = 7) and the read PM4's custom displacement is 0xFFFF (set at the start of a
; frame, "ld -, AL" with PMC = 0xFFFF): in the MiSTer SVP core's memory controller the fetch that follows each read then
; goes to word 0x19xxxx, which no memory answers, and costs no DRAM access.  Genesis Plus GX and ssp16sim apply an
; increment of 128; the address is programmed again for every pixel.
;
; Colour: the texel t (5 bits) indexes the IRAM table of the pixel's position p in its word (QP0..QP3 at words 0x380,
; 0x3A0, 0x3C0, 0x3E0: Q(t) << (12 - 4p); two-pixel samples: QH0, QH1 at 0x340, 0x360), read with "ld A, (A)";
; the values of a word are or-ed in RAM0[ACC] and the word is written through PM4 (write programming set at the
; start of the row, increment 1).
; Constants in RAM (one-word operands): (r3|00) = MODE_RD, (r3|01) = 0x7F00, (r3|10) = 0x8080; (r7|00..11) = the
; table addresses of positions 0..3 (QP0..QP3; in a two-pixel row (r7|00) = QH0, (r7|11) = QH1).

        .macro USTEP S1
        ld A, ram0[V]
        add A, ram0[DV]
        ld ram0[V], A
        ld X, A
        ld A, ram0[U]
        add A, ram0[DU]
        ld ram0[U], A
        bra n=1, S1
        .endm

        .macro ADDR
        and A, (r3|01)
        or A, (r3|10)
        add A, P
        ld EXT6, A
        ld EXT6, (r3|00)
        ld -, EXT4
        .endm

; position 0: colour value to RAM0[ACC]
        .macro PIX0 S1, NX
        USTEP S1
        ADDR
        ld X, EXT4              ; high byte: t = hi(P) = w >> 8
        ld A, P
        or A, (r7|00)
        ld A, (A)
        ld ram0[ACC], A
        bra always, NX
S1:
        ADDR
        ld A, EXT4              ; low byte: t = w & 0x1F
        andi 0x1F
        or A, (r7|00)
        ld A, (A)
        ld ram0[ACC], A
NX:
        .endm

; positions 1, 2: or-ed into RAM0[ACC]; BASE = (r7|01) or (r7|10)
        .macro PIXM S1, NX, BASE
        USTEP S1
        ADDR
        ld X, EXT4
        ld A, P
        or A, BASE
        ld A, (A)
        or A, ram0[ACC]
        ld ram0[ACC], A
        bra always, NX
S1:
        ADDR
        ld A, EXT4
        andi 0x1F
        or A, BASE
        ld A, (A)
        or A, ram0[ACC]
        ld ram0[ACC], A
NX:
        .endm

; position 3: the word complete, written through PM4
        .macro PIX3 S1, NX
        USTEP S1
        ADDR
        ld X, EXT4
        ld A, P
        or A, (r7|11)
        ld A, (A)
        or A, ram0[ACC]
        ld EXT4, A
        bra always, NX
S1:
        ADDR
        ld A, EXT4
        andi 0x1F
        or A, (r7|11)
        ld A, (A)
        or A, ram0[ACC]
        ld EXT4, A
NX:
        .endm

; ---------------------------------------------------------------- Mandelbrot iteration
; z in RAM0[0], [1], c in RAM0[2], [3] (4.12).  a = 2 zx zx + 2 zy zy; escape to E when a >= 0x08000000 (|z|^2 >= 4);
; zx' = hi((a - 4 zy zy) << 3) + cx, zy' = hi(2 zx zy << 4) + cy.
        .macro ITER E
        ld X, (r3|00)
        ld Y, X
        ld A, P
        ld X, (r3|01)
        ld Y, X
        add A, P
        cmpi A, 0x0800
        bra n=0, E
        sub A, P
        sub A, P
        mod always, shl
        mod always, shl
        mod always, shl
        add A, (r3|10)
        ld X, (r3|00)
        ld (r3|00), A
        ld A, P
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        add A, (r3|11)
        ld (r3|01), A
        .endm

; between pass 1 and pass 2: PM4 programmed for writing at the row's 32 words
        .macro WRSETUP
        ld A, ram0[ROWB]
        ld EXT6, A
        ldi EXT6, MODE_INC
        ld EXT4, -
        .endm

        org 0x0000
; ---------------------------------------------------------------- command
wait_cmd:
        ld A, EXT0
        andi 0x02
        bra z=1, wait_cmd
        ld A, EXT3
        ld ram0[K], A
        andi A, 0xFFFF
        subi 0x01
        bra z=1, mandel
        bra always, camera

; ================================================================ command 1: Mandelbrot map
; Columns xc = 0..127, rows y = 0..255; one map word a pixel pair, written through PM4 with increment 1 from
; word 0x8000.
mandel:
        ld -, AL
        ldi EXT6, MAP
        ldi EXT6, MODE_INC
        ld EXT4, -
        ldi A, MAN_CX0
        ld ram0[CXA], A
        ldi A, 127
        ld ram0[XCNT], A
m_col:
        ldi A, MAN_CY0
        ld ram0[CYA], A
        ldi A, 255
        ld ram0[YCNT], A
m_row:
        ld A, ram0[CXA]
        ld (r3|10), A
        ld A, ram0[CYA]
        ld (r3|11), A
        call always, mpix
        andi 0xFF               ; n << 8, low word cleared first
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        ld ram0[W], A
        ld A, ram0[CXA]
        addi A, MAN_HALF
        ld (r3|10), A
        call always, mpix
        or A, ram0[W]
        ld EXT4, A
        ld A, ram0[CYA]
        addi MAN_STEP
        ld ram0[CYA], A
        ld A, ram0[YCNT]
        subi 0x01
        ld ram0[YCNT], A
        bra n=0, m_row
        ld A, ram0[CXA]
        addi MAN_STEP
        ld ram0[CXA], A
        ld A, ram0[XCNT]
        subi 0x01
        ld ram0[XCNT], A
        bra n=0, m_col
        ld A, ram0[K]
        ld EXT3, A
        bra always, wait_cmd

; mpix: z = c, then the 30 tests, two a loop iteration (CNT = 14..0); A = n, the escape test 1..30 (test 2 (14 - CNT)
; + 1 or + 2 of the iteration), 0 when none escapes.  The z computed after test 30 is not used.
mpix:
        ld A, (r3|10)
        ld (r3|00), A
        ld A, (r3|11)
        ld (r3|01), A
        ldi A, 14
        ld ram0[CNT], A
mp_loop:
        ITER mp_e1
        ITER mp_e2
        ld A, ram0[CNT]
        subi 0x01
        ld ram0[CNT], A
        bra n=0, mp_loop
        ldi A, 0x0000
        ret
mp_e1:
        ldi A, 29
        sub A, ram0[CNT]
        sub A, ram0[CNT]
        ret
mp_e2:
        ldi A, 30
        sub A, ram0[CNT]
        sub A, ram0[CNT]
        ret

; ================================================================ command k >= 2: camera frame
camera:
        ld A, ram0[K]
        andi 0x01
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        ld ram0[BUFOFF], A
        ld ram0[ROWB], A
; constants of the pixel loop (one-word operands)
        ldi (r3|00), MODE_RD
        ldi (r3|01), 0x7F00
        ldi (r3|10), 0x8080
        ldi (r7|01), QP1
        ldi (r7|10), QP2
; mailbox: x, y, heading, height, horizon
        ld -, AL
        ldi EXT6, MBOX
        ldi EXT6, MODE_INC
        ld -, EXT4
        ld A, EXT4
        ld ram0[CXV], A
        ld A, EXT4
        ld ram0[CYV], A
        ld A, EXT4
        ld ram0[ANG], A
        ld A, EXT4
        ld ram0[HGT], A
        ld A, EXT4
        ld ram0[HOR], A
; custom displacement 0xFFFF of the read PM4 (the last PM register accessed: the mailbox reads above)
        ld -, AL
        ldi EXT6, 0xFFFF
        ld -, AL
; s = SIN[a], c = SIN[a + 64], -s = SIN[a + 128]
        ld A, ram0[ANG]
        andi 0xFF
        addi A, SIN
        ld A, (A)
        ld ram0[SINA], A
        ld A, ram0[ANG]
        addi 0x40
        andi 0xFF
        addi A, SIN
        ld A, (A)
        ld ram0[COSA], A
        ld A, ram0[ANG]
        addi 0x80
        andi 0xFF
        addi A, SIN
        ld A, (A)
        ld ram0[NSIN], A
        ldi A, 0x0000
        ld ram0[J], A

; ---------------------------------------------------------------- one window row
line:
        ld A, ram0[J]
        sub A, ram0[HOR]
        ld ram0[D], A
        subi 0x01
        bra n=1, sky
; P = 2 H RECIP[d]: z = hi(P) (1/16 texel), ds = hi(P >> 1) (8.8 texels a pixel)
        ld A, ram0[D]
        addi A, RECIP
        ld Y, (A)
        ld A, ram0[HGT]
        ld X, A
        ld A, P
        ld ram0[Z], A
        mod always, shr
        ld ram0[DS], A
; du = hi(2 ds (-s)), dv = hi(2 ds c)
        ld X, A
        ld A, ram0[NSIN]
        ld Y, A
        ld A, P
        ld ram0[DU], A
        ld A, ram0[COSA]
        ld Y, A
        ld A, P
        ld ram0[DV], A
; TMP = hi(2 ds c << 6) = 64 ds c
        ld A, P
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        ld ram0[TMP], A
; u = x + hi(2 ds s << 6) + hi(2 z c << 4) - du: column 0 one step before the first pixel
        ld A, ram0[SINA]
        ld Y, A
        ld A, P
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        add A, ram0[CXV]
        sub A, ram0[DU]
        ld ram0[U], A
        ld A, ram0[Z]
        ld X, A
        ld A, ram0[COSA]
        ld Y, A
        ld A, P
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        add A, ram0[U]
        ld ram0[U], A
; v = y + hi(2 z s << 4) - 64 ds c - dv
        ld A, ram0[SINA]
        ld Y, A
        ld A, P
        mod always, shl
        mod always, shl
        mod always, shl
        mod always, shl
        add A, ram0[CYV]
        sub A, ram0[TMP]
        sub A, ram0[DV]
        eori A, 0x8000          ; held biased by 0x8000 (pass-1 pixel)
        ld ram0[V], A
; PM4 write programming at the row's 32 words; rows 48..95: 128 pixels, 8 a loop iteration; rows 0..47 (the far half
; of the floor): 64 samples two pixels wide (du, dv doubled, colour tables QH0, QH1), 4 a loop iteration; r1 counts
; 16 iterations
        WRSETUP
        ldi Y, 0x0080
        ldi r1, 0xF0
        ld A, ram0[J]
        subi 0x30
        bra n=1, half_row
        ldi (r7|00), QP0
        ldi (r7|11), QP3
px_loop:
        PIX0 px_0s, px_0n
        PIXM px_1s, px_1n, (r7|01)
        PIXM px_2s, px_2n, (r7|10)
        PIX3 px_3s, px_3n
        PIX0 px_4s, px_4n
        PIXM px_5s, px_5n, (r7|01)
        PIXM px_6s, px_6n, (r7|10)
        PIX3 px_7s, px_7n
        ld -, (r1+!)            ; r1 = 0xF1..0xFF, then 0x00 after the last iteration
        ld A, r1
        subi 0xF0
        bra n=0, px_loop
        bra always, next
half_row:
        ldi (r7|00), QH0
        ldi (r7|11), QH1
        ld A, ram0[U]           ; u = u0 - 2 du, v = v0 - 2 dv; steps 2 du, 2 dv
        sub A, ram0[DU]
        ld ram0[U], A
        ld A, ram0[V]
        sub A, ram0[DV]
        ld ram0[V], A
        ld A, ram0[DU]
        add A, ram0[DU]
        ld ram0[DU], A
        ld A, ram0[DV]
        add A, ram0[DV]
        ld ram0[DV], A
hx_loop:
        PIX0 hx_0s, hx_0n
        PIX3 hx_1s, hx_1n
        PIX0 hx_2s, hx_2n
        PIX3 hx_3s, hx_3n
        ld -, (r1+!)
        ld A, r1
        subi 0xF0
        bra n=0, hx_loop
next:
        ld A, ram0[ROWB]
        addi 0x80
        ld ram0[ROWB], A
        ld A, ram0[J]
        addi 0x01
        ld ram0[J], A
        subi 0x60
        bra n=1, line
        ld A, ram0[K]
        ld EXT3, A
        bra always, wait_cmd

; row at or above the horizon: 32 words 0
sky:
        ld A, ram0[ROWB]
        ld EXT6, A
        ldi EXT6, MODE_INC
        ld EXT4, -
        ldi Y, 0x0000
        ldi r4, 0xC0
sky_w:
        ld EXT4, Y
        ld EXT4, Y
        ld EXT4, Y
        ld EXT4, Y
        ld EXT4, Y
        ld EXT4, Y
        ld EXT4, Y
        ld EXT4, Y
        ld -, (r4+!)            ; r4 counts 4 groups: 0xC0..0xC3
        ld A, r4
        subi 0xC4
        bra n=1, sky_w
        bra always, next

; IRAM colour tables QH0, QH1, QP0..QP3 (words 0x340-0x3FF)
        .include "qtab.inc"
