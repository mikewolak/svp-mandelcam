# SVP Mandelbrot Camera Cartridge for the Sega Mega Drive

Sega Mega Drive cartridge program for the Sega Virtua Processor (SVP, Samsung SSP1601 DSP). The SSP computes a 256 x 256 Mandelbrot set in 4.12 fixed point into the SVP DRAM in 0.82 s and then renders a camera flying over it, a perspective floor with rotation and zoom, 128 x 96 pixels in 15 colours, at a locked 60 frames per second. Measured on the SoCKit reference platform running the UMDKv2 SVP cartridge path with SSP clock 26.85 MHz: worst SSP frame time 165 of 262 scan lines, 0 late frames over 105 s (five loops of the 20 s camera path). The SSP output is bit-exact against a C reference model in the instruction-set simulator (1,201 of 1,201 DRAM images) and in Genesis Plus GX (20 of 20 captured frames). Project svp-mandelcam, Mike Wolak, EPROM Foundry Inc.

<p align="center"><img src="docs/img/mandelbrot_map.png" width="512" alt="The 256 x 256 Mandelbrot map in the 15 display colours"></p>
<p align="center"><sub><b>Figure 1.</b> The map the camera flies over: the SSP's output of command 1, 256 x 256 texels, escape counts of at most 30 iterations quantised to the 15 display colours of section 3.6, each texel shown as 2 x 2 pixels. Produced by the bit-exact reference model: <code>gen/svpref -m -p gen/map.ppm</code>, converted to PNG by <code>sips</code> (<code>make map</code>).</sub></p>

<p align="center"><img src="docs/img/camera_gpgx_sheet.png" width="1024" alt="Eight camera frames of the cartridge in Genesis Plus GX"></p>
<p align="center"><sub><b>Figure 2.</b> Emulator frames 240, 420, 510, 600, 690, 780, 960 and 1140 in Genesis Plus GX 4fd32ef through <code>tools/lrshot.c</code> (<code>make shots</code>). The SVP DRAM buffer of each displayed frame equals the reference model. Genesis Plus GX executes 800 SSP instructions a scan line and runs the camera at 30 frames per second (section 5.2).</sub></p>

---

## 1 Requirements

The program runs only on a cartridge that provides the SVP: the Virtua Racing cartridge's Sega 315-5750 or an FPGA
implementation of it, such as the UMDKv2 SVP cartridge image or an emulator with SVP support (Genesis Plus GX,
PicoDrive).  A flash cartridge without an SVP does not run it: the 68000 waits for the SSP's first answer and the
screen stays black.

## 2 Features

| Item | Specification |
|---|---|
| Cartridge image | `gen/mandelcam.bin`, 262,144 bytes, SHA-1 `3bfafdc2b7caeb73fbbf6e5c71a743f87ab3f3cb`; header serial `MK-1229 `, "SV" marker at 0x1C8 |
| SSP program | executes from the SSP's internal program RAM (IRAM, 1,024 words) after a start-up copy from ROM; ROM read only as table data |
| Instruction subset | conditions always, z, n; `mod` shr, shl, neg, abs; ST = 0; external memory through PM4 only (the subset of the MiSTer SSP160x core) |
| Command 1 | Mandelbrot set, 256 x 256, 4.12 fixed point, at most 30 iterations, value = iterations to escape 1-30, 0 inside |
| Commands k >= 2 | one camera frame, 128 x 96 pixels, 4 bits a pixel, map values quantised to 15 colours |
| Camera | 1,200-row scripted path, one row a vertical blank (20 s a loop): orbit, full turn, swoop to a low pass with the horizon in view, climb |
| Display | H32, 256 x 224; window 128 x 96 at screen columns 64-191, rows 64-159 on plane A, palette line 1 |
| Frame transfer | 6,144 bytes a frame by VDP DMA in one vertical blank (three 2 KB transfers); display off after line 159 |
| Frame rate | 60 frames per second, locked (section 3.5) |
| On-screen figures | "FPS dd.d"; "MANDEL s.ss S"; "SSP ddd L" (worst SSP frame of the last second in scan lines); "LATE ddd"; "AT dddd" (camera-path row of that frame) |
| Host tools | strict C99, `getopt()`, GNU command-line form: generator, ROM finisher, reference model, comparator, instruction-set simulator, libretro capture tool |
| Licence | GPL-3.0 (`LICENSE`); `tools/include/libretro.h` MIT |

## 3 General Description

### 3.1 SSP

At reset the SSP executes from program word 0x0400 of the cartridge ROM. It copies the IRAM image (1,024 words at ROM word 0x7200) into IRAM through PM4 at PM address 0x1C8000 (mode 0x081C, increment 1) and jumps to IRAM word 0. From then on every instruction executes from IRAM. The SSP waits for a command in XST (0xA15000), executes it and writes the command number back to XST, which sets bit 0 of 0xA15004.

| Command | Work | Output |
|---|---|---|
| 1 | Mandelbrot set, 128 columns of pixel pairs, 256 rows; one PM4 write a pixel pair | map, DRAM words 0x188000-0x18FFFF |
| k >= 2 | reads the camera mailbox; per window row: distance from a reciprocal table, map step per pixel from a sine table; per sample: one map read through PM4, colour from an IRAM table, four colours packed into a word and written through PM4 | frame buffer k & 1 |

Window rows 0-47 (the far half of the floor) take one map sample for two pixels; rows 48-95 take one sample a pixel. The SSP reads each map word with one DRAM access: the read PM4 uses mode 0x3818 (custom increment) with a custom displacement of 0xFFFF, so the fetch that the MiSTer SVP memory controller starts after each read addresses word 0x19xxxx, where no memory answers.

### 3.2 68000

The 68000 initialises the VDP, writes command 1 and shows the vertical blanks to the answer as "MANDEL s.ss S". For each camera frame it writes the camera-path row (x, y, heading, height, horizon) to the mailbox in the SVP DRAM and writes the command number to XST. While the SSP renders frame k + 1 into one buffer, the 68000 copies frame k from the other buffer to VRAM by DMA from the SVP cell-arrange window at 0x390000 and switches the plane A name table. DMA from the SVP is one word late (svpdoc.txt section 4): the source address is the intended address + 2, and the first word of each transfer is written again by the CPU.

### 3.3 Memory Map

| Space | Address | Content |
|---|---|---|
| SSP program memory | 0x0000-0x0304 | IRAM program |
| SSP program memory | 0x0340-0x03FF | IRAM colour tables QH0, QH1 (two-pixel samples), QP0-QP3 (pixel positions 0-3 of a word), 32 words each |
| SSP program memory | 0x0400-0x0417 | ROM: start-up and IRAM loader |
| SSP program memory | 0x7000, 0x7100 | ROM: SIN (256 words, Q15), RECIP (256 words) |
| SSP program memory | 0x7200-0x75FF | ROM: IRAM image |
| SVP DRAM | 0x180000-0x182FFF (68000 0x300000) | frame area, rows 0-95 of 128 words; buffer 0 at word offset 0, buffer 1 at 32; 4 bits a pixel, left pixel in bits 15-12 |
| SVP DRAM | 0x183000-0x183004 (68000 0x306000) | camera mailbox: x, y (8.8 texels), heading (256 a turn), height H, horizon row |
| SVP DRAM | 0x188000-0x18FFFF (68000 0x310000) | map: word 0x188000 + 256 xc + y holds pixel (xc, y) in bits 15-8 and pixel (xc + 128, y) in bits 7-0, 5 bits each |
| VRAM | 0x0000, 0x1800 | pattern sets of frame parity 0 and 1, 192 patterns each |
| VRAM | 0xC000, 0xE000 | plane A name tables by parity; plane B 0x8000 (blank) |
| VRAM | 0xC800, 0xCC00, 0xD000, 0xF000 | sprite table, H scroll table, 5 x 7 font, blank pattern |

Read at 0x390000 + band x 0x2000 + b x 0x800, the cell-arrange window gives a 32-row band of buffer b as 64 patterns, column-major in 4-pattern columns.

### 3.4 Window Size and Transfer Time

The window size is set by the transfer of each frame to VRAM. At 60 frames per second the VDP's DMA copies one frame from SVP DRAM to VRAM within one vertical blank, lengthened by switching the display off after line 159, the last window line. A 128 x 96 frame at 4 bits a pixel is 6,144 bytes, three 2 KB transfers. The SSP completes a frame in at most 165 of 262 lines, so 37 % of the frame time is unused.

| Figure | Value | Source |
|---|---|---|
| Scan lines a frame, NTSC | 262 | documentation |
| Lines with the display off, line 160 to the end of the frame | 102 | design (H-interrupt at line 159) |
| VDP DMA from 68000 space to VRAM, H32, display off | 167 bytes a line | documentation (VDP DMA transfer rates) |
| Lines for one frame of 6,144 bytes | 37 | calculated from the two rows above |
| SSP frame time, worst, cartridge path | 160-165 lines | measured (section 5.1) |

### 3.5 Pacing

| Rule | Value |
|---|---|
| Frame period | every frame is shown for `period` vertical blanks; `period` = 1 (60 frames per second) at the start |
| Per period | the next command is issued; in the first blank window the previous frame is copied and its name table selected |
| Start | the first 120 camera frames after command 1 make no pacing decision |
| Late answer | an answer after the end of the period: the frame waits for it, `period` doubles (1, 2, 4) and "LATE" counts it; the frame after a late one makes no decision |
| Retry | 300 vertical blanks (5 s) without a late answer halve `period` |
| Camera speed | the path row advances by `period` a frame; the speed on screen is constant at any period |
| Measurement | time stamps in scan lines: 262 a vertical blank plus the V counter (values 0xE5-0xEA occur twice a frame and are read as lines 256-261, an error of up to 6 lines); the 68000 does not poll during a 2 KB DMA transfer (about 12 lines) |

### 3.6 Palette

| Colour | Escape counts | RGB (3 bits a channel) | CRAM |
|---|---|---|---|
| 0 | 0 (inside the set), sky | 0, 0, 0 | 0x0000 |
| 1 | 1 | 0, 0, 2 | 0x0400 |
| 2 | 2 | 0, 0, 3 | 0x0600 |
| 3 | 3 | 0, 1, 4 | 0x0820 |
| 4 | 4 | 0, 2, 5 | 0x0A40 |
| 5 | 5 | 0, 3, 6 | 0x0C60 |
| 6 | 6 | 0, 4, 7 | 0x0E80 |
| 7 | 7 | 1, 5, 7 | 0x0EA2 |
| 8 | 8 | 3, 6, 7 | 0x0EC6 |
| 9 | 9 | 6, 6, 4 | 0x08CC |
| 10 | 10-11 | 4, 6, 1 | 0x02C8 |
| 11 | 12-13 | 3, 5, 1 | 0x02A6 |
| 12 | 14-16 | 2, 5, 0 | 0x00A4 |
| 13 | 17-20 | 1, 4, 0 | 0x0082 |
| 14 | 21-25 | 1, 3, 0 | 0x0062 |
| 15 | 26-30 | 0, 2, 0 | 0x0040 |

Colours 1-5 are the sea, 6-8 the shallows, 9 the sand, 10-15 the land.

## 4 Fixed-Point Arithmetic

P = 2 X Y (signed 16 x 16, 32-bit); hi(v) is bits 31-16 of the 32-bit accumulator.

| Step | Formula |
|---|---|
| Mandelbrot pixel | c = (-8192 + 40 x, -5120 + 40 y) in 4.12 (x from -2.0, y from -1.25, step 2.5 / 256); z = c |
| Escape test i = 1..30 | a = 2 zx zx + 2 zy zy (mod 2^32); escape with value i when a - 0x08000000 >= 0; no escape in 30 tests: value 0 |
| Iteration | zx' = hi((a - 4 zy zy) << 3) + cx, zy' = hi(2 zx zy << 4) + cy |
| Tables | SIN[i] = round(32767 sin(2 pi i / 256)); RECIP[d] = min(32767, round(32768 / d)) |
| Row distance | d = j - horizon (d <= 0: row of colour 0); P = 2 H RECIP[d]; z = hi(P), 1/16 texel; ds = hi(P >> 1), 8.8 texels a pixel |
| Steps | du = hi(2 ds SIN[a + 128]), dv = hi(2 ds SIN[a + 64]); rows 0-47: doubled |
| Row start | u = x + hi(2 ds SIN[a] << 6) + hi(2 z SIN[a + 64] << 4) - du; v = y + hi(2 z SIN[a] << 4) - hi(2 ds SIN[a + 64] << 6) - dv; rows 0-47: one more step back |
| Sample | u += du, v += dv; value = byte (u >> 8 >= 128 ? low : high) of map word 0x8000 + (u & 0x7F00) + (v >> 8); colour = section 3.6 |
| Map address on the SSP | (u & 0x7F00) + 0x8080 + hi(2 (v + 0x8000) 0x0080): one multiply-add, v held biased by 0x8000 |

## 5 Measured Results

### 5.1 Cartridge Path

SoCKit reference platform running the UMDKv2 SVP cartridge path with the LX9 cartridge's SDRAM timing, SSP clock 26.85 MHz, cartridge image `3bfafdc2`.

| Figure | Value |
|---|---|
| Mandelbrot, command 1 | 0.82 s |
| Frame rate | 60.0 frames per second |
| Worst SSP frame time ("SSP ddd L") | 160-165 of 262 scan lines |
| Late answers ("LATE") | 0 over 105 s, five loops of the camera path |

### 5.2 Genesis Plus GX

| Figure | Value |
|---|---|
| Mandelbrot, command 1 | 1.60 s |
| Frame rate | 30.0 frames per second (period 2); Genesis Plus GX executes 800 SSP instructions a scan line, 209,600 a frame |
| Worst SSP frame time | 243-292 scan lines |
| Late answers | one every 5 s, the retry of period 1 |

### 5.3 Instruction-Set Simulator

ssp16sim counts instructions, two-cycle instructions (extension word or program-memory operand) and PM4 DRAM reads from the first instruction fetched from IRAM; it models no wait states. Cycles = instructions + two-cycle instructions.

| Figure | Value |
|---|---|
| Command 1 | 19,609,757 instructions, 21,731,469 cycles, 0.809 s at 26.85 MIPS |
| Camera frame, all 1,200 path rows | at most 205,389 instructions (mean 196,323), at most 235,536 cycles (mean 220,579), 8.77 ms at 26.85 MIPS |
| DRAM reads a camera frame | at most 9,221 (mean 9,051), including 5 mailbox reads; 3,072 frame-buffer writes |
| Instructions fetched from ROM after start-up | 0 |
| Start-up | 6,155 instructions |

## 6 Building

1. Install the external tools of section 8 and put them on the path, or name them on the command line.  The
   assembler builds from its repository with a C99 compiler:
   `git clone https://github.com/mikewolak/ssp16as.git ../ssp16as && make -C ../ssp16as`, then
   `make SSP16AS=../ssp16as/ssp16as` in this repository.
2. `make` (or `make SSP16AS=/path/to/ssp16as M68K=/path/to/m68k-elf-`) builds the host tools in `gen/`, generates the tables, assembles `cart/iram.s` at word 0, converts it to `gen/iram.inc`, assembles `cart/demo.s` over the 68000 binary and writes `gen/mandelcam.bin`.
3. `make check` runs the checks of section 7.1.
4. `make shots CORE=/path/to/genesis_plus_gx_libretro.dylib` runs the checks of section 7.2.
5. `make map` writes `gen/map.png` (Figure 1).
6. `make clean` removes `gen/`.

## 7 Checks

### 7.1 make check

1. `ssp16sim` runs command 1 from an all-zero DRAM and IRAM; `svpref -m` computes the map; `dramcmp` compares the two 128 KB images.
2. For 28 camera-path rows, `svpref -w` writes the mailbox into the reference map image, `ssp16sim` runs the camera command on it, `svpref -k` renders the same command, `dramcmp` compares the full images.
3. The summary goes to `gen/check.log`.

| Check | Result |
|---|---|
| Command 1 | 0 of 65,536 words differ |
| 28 camera rows | 0 of 65,536 words differ in each |
| All 1,200 camera rows (same procedure) | 1,200 of 1,200 images equal |

### 7.2 make shots

1. `lrshot` runs the cartridge in Genesis Plus GX for 1,900 video frames and writes the screen, the SVP DRAM and the 68000 work RAM at 21 frames.
2. The 68000 variables `fps_shown`, `period`, `misses`, `ssp_lines_shown`, `ssp_row_shown`, `mandel_cs`, `cam_k` and `cam_row` are read at their link addresses.
3. The map and the buffer of the displayed frame are compared with the reference model (`dramcmp -m`, `dramcmp -b`).
4. Screens are converted to PNG by `sips`; the summary goes to `gen/shots.log`.

| Check | Result |
|---|---|
| Map in the emulator DRAM | 20 of 20 frames equal |
| Displayed frame buffer | 20 of 20 frames equal |

## 8 External Tools

| Tool | Origin | Revision | Licence | Needed for |
|---|---|---|---|---|
| ssp16as, SSP1601 assembler (`SSP16AS`) | Mike Wolak, EPROM Foundry Inc., https://github.com/mikewolak/ssp16as | 65ba3b7 | MIT | make, check, shots, map |
| m68k-elf-gcc, GNU Binutils (`M68K` prefix) | GNU project | GCC 16.2.0, Binutils 2.47 | GPL-3.0 with the GCC runtime exception | make, check, shots, map |
| C99 compiler with libm (`CC`) | any; tested with Apple clang 21.0.0 | | Apache-2.0 with LLVM exception (clang) | host tools |
| Genesis Plus GX libretro core (`CORE`) | Charles MacDonald, Eke-Eke; SVP emulation Grazvydas Ignotas; repository libretro/Genesis-Plus-GX | 4fd32ef | non-commercial (its LICENSE.txt) | shots |
| sips | Apple, part of macOS | | macOS licence | PNG conversion in shots and map |
| svpdoc.txt (in Genesis Plus GX `core/cart_hw/svp/`) | Grazvydas Ignotas | 4fd32ef | as Genesis Plus GX | SVP register and memory reference |

## 9 Host Tools

| Tool | Function |
|---|---|
| `mkdemo` | writes `gen/tables.inc` (SIN, RECIP), `gen/qtab.inc` (IRAM colour tables), `gen/addr.inc` (table addresses), `gen/demo.h` (CRAM image, camera path); converts `gen/iram.raw` to `gen/iram.inc` (at most 1,024 words) |
| `mkrom` | pads the image to a power of two of at least 256 KB, writes the ROM end at 0x1A4 and the header checksum at 0x18E |
| `svpref` | bit-exact reference model: map (`-m`), mailbox from the camera path (`-w N`), camera frame (`-k K`), map image (`-p`) |
| `dramcmp` | word comparison of two DRAM images, whole, map (`-m`) or one frame buffer (`-b B`), with the location of each difference |
| `ssp16sim` | SSP1601 instruction-set simulator of the subset, with IRAM; DRAM image in and out |
| `lrshot` | headless libretro front end: screen (PPM), SVP DRAM and 68000 work RAM at chosen frames |

Each tool accepts `--help` and `--version`, writes diagnostics as `PROG: message` on standard error and documents its exit status in `--help`.

## 10 Provenance and Licences

| Component | Origin | Licence |
|---|---|---|
| `cart/`, `tools/` except `tools/include/`, `Makefile`, `docs/` | Mike Wolak, EPROM Foundry Inc.; 68000 framework (handshake, SVP DMA, display-off H-interrupt, FPS sprites, font), `ssp16sim.c`, `lrshot.c` and the ROM finishing step derived from earlier SVP cartridge work of the same author | GPL-3.0 (`LICENSE`) |
| `tools/include/libretro.h` | The RetroArch team, libretro API | MIT (notice in the file) |
| Figure 2 | Genesis Plus GX 4fd32ef captures from `make shots` | GPL-3.0 (this repository) |

## 11 Files

| Path | Content |
|---|---|
| `cart/iram.s` | SSP program executed from IRAM |
| `cart/demo.s`, `cart/common.inc` | SSP start-up, IRAM loader and table placement; shared equates |
| `cart/main.c`, `cart/crt0.s`, `cart/cart.ld` | 68000 program, vectors and header, link map |
| `tools/tables.c`, `tools/tables.h` | tables, palette, quantisation and camera path shared by mkdemo and svpref |
| `tools/cli.c`, `tools/cli.h` | command-line conventions of the host tools |
| `tools/mkdemo.c`, `tools/mkrom.c`, `tools/svpref.c`, `tools/dramcmp.c`, `tools/ssp16sim.c`, `tools/lrshot.c` | host tools |
| `tools/include/libretro.h` | libretro API header |
| `docs/img/` | figures |
| `docs/datasheet/` | data sheet SVP-MC-1 (Markdown source, HTML, PDF) |
| `LICENSE` | GNU General Public License version 3 |
| `Makefile` | build, check, shots, map |
