; common.inc -- equates shared by the ROM part (cart/demo.s) and the IRAM part (cart/iram.s) of the SSP program of
; the SVP Mandelbrot camera cartridge.  Project svp-mandelcam, Mike Wolak, EPROM Foundry Inc.
; SPDX-License-Identifier: GPL-3.0-only
;
; RAM0: 0x00..0x03 (r3|00..|11): zx, zy, cx, cy of the Mandelbrot pixel; 0x10..0x2B variables; 0x80..0xFF texel
; values of the window row (pass 1, through r1).  RAM1: 0x00..0x01 (r7|00, r7|01) constants of the
; pixel loop.
K       equ 0x10        ; command from the 68000
BUFOFF  equ 0x11        ; (k & 1) * 32
CXV     equ 0x12        ; camera x, 8.8 texels
CYV     equ 0x13        ; camera y
ANG     equ 0x14        ; heading, 256 a turn
HGT     equ 0x15        ; height H
HOR     equ 0x16        ; horizon row
COSA    equ 0x17        ; SIN[a + 64]
SINA    equ 0x18        ; SIN[a]
NSIN    equ 0x19        ; SIN[a + 128]
J       equ 0x1A        ; window row 0..95
ROWB    equ 0x1B        ; DRAM word offset of the row: 128 j + BUFOFF
Z       equ 0x1C        ; distance of the row, 1/16 texel
DS      equ 0x1D        ; texels a pixel, 8.8
U       equ 0x1E        ; map u, 8.8 (column = u >> 8)
V       equ 0x1F        ; map v, 8.8 (row = v >> 8)
DU      equ 0x20
DV      equ 0x21
T       equ 0x22        ; scratch
D       equ 0x23        ; j - horizon
TMP     equ 0x24
W       equ 0x25        ; Mandelbrot: high pixel of the word
CXA     equ 0x26        ; Mandelbrot: cx of column xc
CYA     equ 0x27        ; Mandelbrot: cy of row y
XCNT    equ 0x28        ; Mandelbrot: columns left - 1
YCNT    equ 0x29        ; Mandelbrot: rows left - 1
CNT     equ 0x2A        ; Mandelbrot: iteration pairs left - 1
STREAM  equ 0x2B        ; loader: program-memory address read with ((r2))
ACC     equ 0x2C        ; camera: colour word being assembled
MODE_RD    equ 0x3818   ; PMC mode: DRAM (address bits 20..16 = 0x18), custom increment (bits 13..11 = 7)
MODE_INC   equ 0x0818   ; PMC mode: DRAM, increment 1
MBOX       equ 0x3000   ; mailbox, DRAM word 0x183000
MAP        equ 0x8000   ; map, DRAM word 0x188000
MAN_CX0    equ 0xE000   ; -2.0 in 4.12
MAN_CY0    equ 0xEC00   ; -1.25
MAN_HALF   equ 0x1400   ; 128 pixels * 40
MAN_STEP   equ 0x28     ; 2.5 / 256 in 4.12

MODE_IRAM  equ 0x081C   ; PMC mode: IRAM (address bits 20..16 = 0x1C), increment 1
IRAM_PM    equ 0x8000   ; IRAM word 0 as PM address 0x1C8000 (svpdoc.txt section 3)
