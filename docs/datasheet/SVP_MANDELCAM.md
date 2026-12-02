---
doccls: Data Sheet
pn: SVP-MC-1
rev: Rev.&nbsp;1.0
contact_right: Sega Mega Drive cartridge program &middot; SVP (SSP1601) &middot; image SHA-1 3bfafdc2
title: SVP Mandelbrot Camera &mdash; Mandelbrot Set and 60&nbsp;FPS Perspective Camera on the Sega Virtua Processor
subtitle: A Sega Mega Drive cartridge program in which the SSP1601 of the SVP computes a 256 x 256 Mandelbrot set in 4.12 fixed point and renders a camera flying over it, perspective floor with rotation and zoom, 128 x 96 pixels in 15 colours, while the 68000 copies each frame to VRAM in one vertical blank. All SSP code after start-up executes from the SSP's internal program RAM. Values measured on the SoCKit reference platform running the UMDKv2 SVP cartridge path, in Genesis Plus GX and in the instruction-set simulator ssp16sim.
footer_left: Rev.&nbsp;1.0 &nbsp;|&nbsp; SVP-MC-1 SVP Mandelbrot Camera
footer_right: svp-mandelcam
legal: Program, tools and document by Mike Wolak, EPROM Foundry Inc., project svp-mandelcam, licensed under GPL-3.0; libretro.h is the RetroArch team's (MIT). Genesis Plus GX is the work of Charles MacDonald, Eke-Eke and Grazvydas Ignotas under its own licence. Sega, Mega Drive and Virtua Processor are names of Sega Corporation.
---
::: front
#### HIGHLIGHTS (MEASURED)
- 60.0 frames per second locked on the cartridge path; 0 late frames over 105&nbsp;s (five loops of the 20&nbsp;s camera path).
- Worst SSP frame time 160-165 of 262 scan lines on the cartridge path.
- Mandelbrot set, 256 x 256, at most 30 iterations: 0.82&nbsp;s on the cartridge path.
- SSP output bit-exact against the C reference model: 1,201 of 1,201 DRAM images in ssp16sim, 20 of 20 frames in Genesis Plus GX.
::: col
#### DEVICE
| Item | Value |
|---|---|
| Cartridge image | `mandelcam.bin`, 262,144 bytes, SHA-1 `3bfafdc2b7caeb73fbbf6e5c71a743f87ab3f3cb` |
| SSP program | IRAM 0x0000-0x0304, colour tables 0x0340-0x03FF; ROM start-up 0x0400 |
| Window | 128 x 96 pixels, 4 bits, 15 colours, H32 plane A |
| Frame transfer | 6,144 bytes by VDP DMA in one vertical blank |

#### CONDITIONS
| Platform | Conditions |
|---|---|
| Cartridge path | SoCKit reference platform, UMDKv2 SVP cartridge path with LX9 SDRAM timing, SSP 26.85&nbsp;MHz, NTSC |
| Emulator | Genesis Plus GX 4fd32ef libretro core, default options |
| Simulator | ssp16sim 1.0.0: instructions and two-cycle instructions, no wait states |
:::


## Requirements

The program runs only on a cartridge that provides the SVP: the Virtua Racing cartridge's Sega 315-5750 or an FPGA
implementation of it, such as the UMDKv2 SVP cartridge image, or an emulator with SVP support.  A flash cartridge
without an SVP does not run it: the 68000 waits for the SSP's first answer and the screen stays black.

## Description

At reset the SSP copies its program (1,024 words) from cartridge ROM into its internal program RAM through PM4 at PM address 0x1C8000 and executes it there. Command 1 computes the Mandelbrot set into the SVP DRAM, two pixels a word. Each command k >= 2 renders one camera frame: per window row a distance from a reciprocal table and a map step from a sine table; per sample one map read through PM4, a colour from an IRAM table, four colours packed into a word and written through PM4. Window rows 0-47, the far half of the floor, take one sample for two pixels.

The 68000 issues the commands, writes the camera parameters (x, y, heading, height, horizon) to a mailbox in the SVP DRAM, copies each finished frame from the SVP cell-arrange window to VRAM by DMA while the SSP renders the next one, and switches the name table. Every frame is shown for one vertical blank; after a late answer the period doubles to 2 or 4 and returns to 1 after 5&nbsp;s without one. The camera-path row advances by the period, so the camera speed is constant.

{{img ../img/mandelbrot_map.png The map the camera flies over: the SSP's output of command 1, 256 x 256 texels, escape counts of at most 30 iterations quantised to 15 colours, each texel 2 x 2 pixels. Produced by the reference model (svpref -m -p, make map) and converted to PNG by sips.}}

## Window Size and Transfer Time

The window size is set by the transfer of each frame to VRAM. At 60 frames per second the VDP's DMA copies one frame from SVP DRAM to VRAM within one vertical blank, lengthened by switching the display off after line 159, the last window line. A 128 x 96 frame at 4 bits a pixel is 6,144 bytes, three 2&nbsp;KB transfers. The SSP completes a frame in at most 165 of 262 lines, so 37&nbsp;% of the frame time is unused.

| Figure | Value | Source |
|---|---|---|
| Scan lines a frame, NTSC | 262 | documentation |
| Lines with the display off, line 160 to the end of the frame | 102 | design (H-interrupt at line 159) |
| VDP DMA from 68000 space to VRAM, H32, display off | 167 bytes a line | documentation (VDP DMA transfer rates) |
| Lines for one frame of 6,144 bytes | 37 | calculated from the two rows above |
| SSP frame time, worst, cartridge path | 160-165 lines | measured |

## Measured Results

| Figure | Cartridge path | Genesis Plus GX | ssp16sim |
|---|---|---|---|
| Mandelbrot, command 1 | 0.82&nbsp;s | 1.60&nbsp;s | 21,731,469 cycles; 0.809&nbsp;s at 26.85&nbsp;MIPS |
| Frame rate | 60.0 frames per second | 30.0 frames per second (800 SSP instructions a line) | &mdash; |
| Worst SSP frame time | 160-165 of 262 lines | 243-292 lines | 235,536 cycles, 8.77&nbsp;ms at 26.85&nbsp;MIPS |
| Late answers | 0 over 105&nbsp;s | one each 5&nbsp;s (retry of period 1) | &mdash; |
| Camera frame, all 1,200 path rows | &mdash; | &mdash; | at most 205,389 instructions, mean 196,323 |
| DRAM reads a camera frame | &mdash; | &mdash; | at most 9,221, mean 9,051; 3,072 writes |
| Bit-exact against the reference model | &mdash; | 20 of 20 frames (map and displayed buffer) | 1,201 of 1,201 DRAM images |

{{img ../img/camera_gpgx_sheet.png Camera frames 240, 420, 510, 600, 690, 780, 960 and 1140 in Genesis Plus GX 4fd32ef through lrshot (make shots).}}

## Memory Map

| Space | Address | Content |
|---|---|---|
| SSP program memory | 0x0000-0x0304 | IRAM program |
| SSP program memory | 0x0340-0x03FF | IRAM colour tables QH0, QH1, QP0-QP3 |
| SSP program memory | 0x0400-0x0417, 0x7000-0x75FF | ROM: start-up and loader; SIN, RECIP, IRAM image |
| SVP DRAM | 0x180000-0x182FFF | frame area, rows 0-95 of 128 words; buffers at word offsets 0 and 32 |
| SVP DRAM | 0x183000-0x183004 | camera mailbox |
| SVP DRAM | 0x188000-0x18FFFF | map: word 0x188000 + 256 xc + y holds pixels (xc, y) and (xc + 128, y), 5 bits each |
| VRAM | 0x0000, 0x1800 | pattern sets by frame parity, 192 patterns each |
| VRAM | 0xC000, 0xE000, 0x8000 | plane A name tables by parity, plane B (blank) |

## Palette

| Colour | Escape counts | RGB, 3 bits a channel | CRAM |
|---|---|---|---|
| 0 | 0 (inside the set), sky | 0, 0, 0 | 0x0000 |
| 1-5 | 1, 2, 3, 4, 5 | (0,0,2) (0,0,3) (0,1,4) (0,2,5) (0,3,6) | 0x0400 0x0600 0x0820 0x0A40 0x0C60 |
| 6-8 | 6, 7, 8 | (0,4,7) (1,5,7) (3,6,7) | 0x0E80 0x0EA2 0x0EC6 |
| 9 | 9 | (6,6,4) | 0x08CC |
| 10-15 | 10-11, 12-13, 14-16, 17-20, 21-25, 26-30 | (4,6,1) (3,5,1) (2,5,0) (1,4,0) (1,3,0) (0,2,0) | 0x02C8 0x02A6 0x00A4 0x0082 0x0062 0x0040 |

## Build and Checks

1. `make` with the external tools SSP16AS (ssp16as 65ba3b7, MIT) and M68K (m68k-elf-gcc 16.2.0) writes `gen/mandelcam.bin`.
2. `make check`: ssp16sim against the reference model svpref for command 1 and 28 camera-path rows, whole DRAM images compared word by word: 29 of 29 equal.
3. `make shots CORE=...`: Genesis Plus GX captures; map and displayed buffer compared with the reference model: 20 of 20 equal.
