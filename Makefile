# Makefile -- SVP Mandelbrot camera cartridge.  Project svp-mandelcam, Mike Wolak, EPROM Foundry Inc.
# SPDX-License-Identifier: GPL-3.0-only
#   make          gen/mandelcam.bin and the host tools in gen/
#   make check    ssp16sim: command 1 and the camera frames of CHECK_ROWS against svpref, bit-exact (gen/check.log)
#   make shots    Genesis Plus GX through lrshot: frames SHOT_FRAMES as PPM and PNG, the 68000's FPS and Mandelbrot
#                 time read from its work RAM (gen/shots.log)
#   make map      the Mandelbrot map as displayed (svpref -p, 512 x 512 PPM), converted to gen/map.png by sips (macOS)
VERSION   = 1.0.0
# External tools (README section 7): the SSP1601 assembler (make all), the m68k-elf cross compiler prefix (make all),
# the Genesis Plus GX libretro core (make shots only).  Override on the command line, e.g. make SSP16AS=/path/ssp16as
SSP16AS  ?= ssp16as
M68K     ?= m68k-elf-
CORE     ?= genesis_plus_gx_libretro.dylib
M68KFLAGS = -m68000 -O2 -ffreestanding -fno-builtin -nostdlib -Wall -Wextra -std=c99
CC        = cc
CFLAGS    = -std=c99 -O2 -Wall -Wextra -pedantic -DPROG_VERSION='"$(VERSION)"'
B         = gen
T         = tools

# camera-path rows checked by make check (command k = row + 2)
CHECK_ROWS  = 0 1 2 3 50 100 150 200 250 300 350 400 450 500 550 600 650 700 750 800 850 900 950 1000 1050 1100 1150 1199
# emulator frames captured by make shots (60 a second)
SHOT_FRAMES = 60 150 240 330 420 510 600 690 780 870 960 1050 1140 1230 1320 1410 1500 1590 1680 1770 1860
SHOT_RUN    = 1900

TOOLS = $(B)/mkdemo $(B)/mkrom $(B)/svpref $(B)/dramcmp $(B)/ssp16sim $(B)/lrshot

all: $(B)/mandelcam.bin $(TOOLS)

$(B)/mkdemo: $(T)/mkdemo.c $(T)/tables.c $(T)/tables.h $(T)/cli.c $(T)/cli.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -o $@ $(T)/mkdemo.c $(T)/tables.c $(T)/cli.c -lm
$(B)/svpref: $(T)/svpref.c $(T)/tables.c $(T)/tables.h $(T)/cli.c $(T)/cli.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -o $@ $(T)/svpref.c $(T)/tables.c $(T)/cli.c -lm
$(B)/dramcmp: $(T)/dramcmp.c $(T)/tables.h $(T)/cli.c $(T)/cli.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -o $@ $(T)/dramcmp.c $(T)/cli.c
$(B)/mkrom: $(T)/mkrom.c $(T)/cli.c $(T)/cli.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -o $@ $(T)/mkrom.c $(T)/cli.c
$(B)/ssp16sim: $(T)/ssp16sim.c $(T)/cli.c $(T)/cli.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -o $@ $(T)/ssp16sim.c $(T)/cli.c
$(B)/lrshot: $(T)/lrshot.c $(T)/cli.c $(T)/cli.h $(T)/include/libretro.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -I$(T)/include -o $@ $(T)/lrshot.c $(T)/cli.c

$(B)/tables.inc $(B)/qtab.inc $(B)/addr.inc $(B)/demo.h: $(B)/mkdemo
	$(B)/mkdemo -a $(B)/tables.inc -q $(B)/qtab.inc -e $(B)/addr.inc -c $(B)/demo.h
$(B)/iram.raw: cart/iram.s cart/common.inc $(B)/addr.inc $(B)/qtab.inc
	$(SSP16AS) asm -f raw -I $(B) -l $(B)/iram.lst -o $@ cart/iram.s
$(B)/iram.inc: $(B)/iram.raw $(B)/mkdemo
	$(B)/mkdemo -r $(B)/iram.raw -i $@

$(B)/crt0.o: cart/crt0.s
	@mkdir -p $(B)
	$(M68K)gcc -m68000 -c -x assembler-with-cpp -DHDR_SERIAL='"MK-1229 "' -o $@ cart/crt0.s
$(B)/main.o: cart/main.c $(B)/demo.h
	$(M68K)gcc $(M68KFLAGS) -I$(B) -c -o $@ cart/main.c
$(B)/m68k.bin: $(B)/crt0.o $(B)/main.o cart/cart.ld
	$(M68K)gcc -m68000 -nostdlib -T cart/cart.ld -o $(B)/m68k.elf $(B)/crt0.o $(B)/main.o -lgcc
	$(M68K)objcopy -O binary $(B)/m68k.elf $@
$(B)/cart.raw: $(B)/m68k.bin cart/demo.s cart/common.inc $(B)/tables.inc $(B)/addr.inc $(B)/iram.inc
	$(SSP16AS) asm -I $(B) -b $(B)/m68k.bin -l $(B)/demo.lst -o $@ cart/demo.s
$(B)/mandelcam.bin: $(B)/cart.raw $(B)/mkrom
	$(B)/mkrom $(B)/cart.raw $@

$(B)/ref_1.dram: $(B)/svpref
	$(B)/svpref -q -m -o $@

check: all $(B)/ref_1.dram
	@set -e; log=$(B)/check.log; : > $$log; \
	$(B)/ssp16sim -o $(B)/sim_1.dram $(B)/mandelcam.bin 1 | tee -a $$log; \
	$(B)/dramcmp $(B)/ref_1.dram $(B)/sim_1.dram | tee -a $$log; \
	for i in $(CHECK_ROWS); do k=$$((i + 2)); \
	  $(B)/svpref -q -i $(B)/ref_1.dram -w $$i -o $(B)/in_$$k.dram; \
	  $(B)/ssp16sim -i $(B)/in_$$k.dram -o $(B)/sim_$$k.dram $(B)/mandelcam.bin $$k | tee -a $$log; \
	  $(B)/svpref -q -i $(B)/in_$$k.dram -k $$k -o $(B)/ref_$$k.dram; \
	  $(B)/dramcmp $(B)/ref_$$k.dram $(B)/sim_$$k.dram | tee -a $$log; \
	done; \
	awk '/^command 1:/ { printf "Mandelbrot: %d instructions, %d cycles, %.3f s at 26.85 MIPS\n", $$3, $$10, $$10 / 26.85e6 } \
	     /^command [0-9]+:/ && $$2 != "1:" { n++; c = $$10; s += c; if (n == 1 || c < lo) lo = c; if (c > hi) hi = c; if ($$3 > ih) ih = $$3 } \
	     / 0 of 65536 words differ/ { eq++ } \
	     END { printf "camera: %d frames, cycles min %d max %d mean %.0f; %.2f ms max at 26.85 MIPS (budget 16.7 ms)\n", n, lo, hi, s / n, hi / 26850.0; \
	           printf "camera: at most %d instructions a frame against 448000 (16.7 ms at 26.85 MIPS)\n", ih; \
	           printf "bit-exact: %d of %d DRAM images\n", eq, n + 1 }' $$log | tee -a $$log

shots: all $(B)/ref_1.dram
	@set -e; log=$(B)/shots.log; s=$(B)/shots; mkdir -p $$s; : > $$log; \
	$(B)/lrshot -q $(CORE) $(B)/mandelcam.bin $(SHOT_RUN) $$s/gpgx $(SHOT_FRAMES); \
	sym() { $(M68K)nm $(B)/m68k.elf | awk -v n=$$1 '$$3 == n { print $$1 }'; }; \
	ramw() { od -An -tu2 -j $$(( 0x$$(sym $$2) & 0xFFFF )) -N2 $$1 | tr -d ' '; }; \
	for f in $(SHOT_FRAMES); do n=$$(printf '%04d' $$f); \
	  sips -s format png $$s/gpgx_$$n.ppm --out $$s/gpgx_$$n.png >/dev/null 2>&1 || true; \
	  fps=$$(ramw $$s/gpgx_$$n.ram fps_shown); man=$$(ramw $$s/gpgx_$$n.ram mandel_cs); \
	  k=$$(ramw $$s/gpgx_$$n.ram cam_k); row=$$(ramw $$s/gpgx_$$n.ram cam_row); \
	  per=$$(ramw $$s/gpgx_$$n.ram period); mis=$$(ramw $$s/gpgx_$$n.ram misses); \
	  sl=$$(ramw $$s/gpgx_$$n.ram ssp_lines_shown); sr=$$(ramw $$s/gpgx_$$n.ram ssp_row_shown); \
	  line="frame $$f: FPS x10 $$fps, period $$per, late answers $$mis, SSP lines $$sl at row $$sr, Mandelbrot 1/100 s $$man"; \
	  if [ $$man -gt 0 ]; then \
	    line="$$line, map: $$($(B)/dramcmp -m $(B)/ref_1.dram $$s/gpgx_$$n.dram 2>/dev/null | sed 's/.*: //')"; fi; \
	  if [ $$k -ge 2 ]; then \
	    $(B)/svpref -q -i $$s/gpgx_$$n.dram -w $$row -k $$k -o $$s/ref_$$n.dram; \
	    line="$$line, command $$k (row $$row) buffer $$((k & 1)): $$($(B)/dramcmp -b $$((k & 1)) $$s/ref_$$n.dram $$s/gpgx_$$n.dram 2>/dev/null | sed 's/.*: //')"; fi; \
	  echo "$$line" | tee -a $$log; done

map: $(B)/svpref
	$(B)/svpref -m -p $(B)/map.ppm
	sips -s format png $(B)/map.ppm --out $(B)/map.png >/dev/null

clean:
	rm -rf $(B)

.PHONY: all check shots map clean
