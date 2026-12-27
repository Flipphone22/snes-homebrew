# make            build/stdoom.sfc and build/st018.rom
# make WARP=8     the same, but starts a game and after 3 seconds leaves the level as if it were map 8, into build/warp8
# make DEMO=demo1 the same with a traced -timedemo, into build/demo1
ROOT    := ..
ENGINE  := $(ROOT)/ext/femto-doom/src
ARM     := $(ROOT)/tools/armgcc8/bin/arm-none-eabi-
CC65    := $(ROOT)/tools/cc65/bin
PYTHON  := python
WAD     := $(ROOT)/build/femto.wad
OUT     := build$(if $(DEMO),/$(DEMO)$(if $(NODRAW),-nodraw))$(if $(WARP),/warp$(WARP))
GEN     := build/gen

OPTIONS := -DW_FETCH -DSCREEN_WIDTH=240 -DSCREEN_HEIGHT=160 -DVIEW_WINDOW_WIDTH=80 \
  -DVIEW_WINDOW_HEIGHT=58 -DMAP_WIDTH=80 -DNUKAGE_COLOR=104 -DMAX_DRAWSEGS=64 -DMAX_OPENINGS=512 \
  -DMAX_INTERCEPTS=128 -DSMALL_TRIG -DST_PARTIAL_REFRESH
CFLAGS  := -mcpu=arm60 -marm -Os -std=gnu11 -ffreestanding -fno-short-enums -ffunction-sections \
  -fdata-sections -fno-common -fno-tree-loop-distribute-patterns -w $(OPTIONS) -Iengine -Ibuild/src -Iarm -I$(GEN)
ifdef DEMO
DEMOFLAGS := -DDEMO_TEST='"$(DEMO)"' -DDEMO_ARGS='$(if $(NODRAW),"-nodraw","-draw")'
endif

ifdef WARP
DEMOFLAGS := -DWARP_TEST=$(WARP)
endif

SRCS := $(notdir $(wildcard $(ENGINE)/*.c))
OBJS := $(SRCS:%.c=build/obj/%.o) build/obj/libc.o build/obj/fastmap.o build/obj/crt0.o

all: $(OUT)/stdoom.sfc

$(GEN)/assets.bin: tools/build_assets.py tools/spc.py $(WAD)
	@mkdir -p $(GEN)
	$(PYTHON) tools/build_assets.py $(WAD) $(GEN)

# The engine's sources are copied next to ours, which take their place: engine/ has the files that differ.
HEADERS := $(wildcard engine/*.h) arm/protocol.h
build/src/%.c: engine/%.c
	@mkdir -p build/src
	cp $< $@
build/src/%.c: $(ENGINE)/%.c
	@mkdir -p build/src
	cp $< $@
ENGINEHEADERS := $(patsubst $(ENGINE)/%,build/src/%,$(wildcard $(ENGINE)/*.h))
build/src/%.h: $(ENGINE)/%.h $(wildcard engine/*.h)
	@mkdir -p build/src
	cp $(if $(wildcard engine/$*.h),engine/$*.h,$<) $@
build/obj/%.o: build/src/%.c $(HEADERS) $(ENGINEHEADERS) Makefile
	@mkdir -p build/obj
	$(ARM)gcc $(CFLAGS) -c $< -o $@
.PRECIOUS: build/src/%.c
build/obj/fastmap.o: arm/fastmap.c $(HEADERS) $(ENGINEHEADERS) $(GEN)/assets.bin Makefile
	$(ARM)gcc $(CFLAGS) -c $< -o $@
build/obj/libc.o: arm/libc.c Makefile
	@mkdir -p build/obj
	$(ARM)gcc $(CFLAGS) -c $< -o $@
build/obj/crt0.o: arm/crt0.S
	@mkdir -p build/obj
	$(ARM)gcc -mcpu=arm60 -marm -c $< -o $@
$(OUT)/platform.o: arm/platform.c $(HEADERS) $(ENGINEHEADERS) $(GEN)/assets.bin Makefile
	@mkdir -p $(OUT)
	$(ARM)gcc $(CFLAGS) $(DEMOFLAGS) -c $< -o $@

$(OUT)/st018.elf: $(OBJS) $(OUT)/platform.o arm/st018.ld
	$(ARM)gcc -mcpu=arm60 -marm -nostdlib -Wl,--gc-sections,-Map=$(OUT)/st018.map -T arm/st018.ld $(OBJS) $(OUT)/platform.o -o $@
	$(ARM)objcopy -O binary -j .text -j .data $@ $(OUT)/prog.bin
	$(ARM)objcopy -O binary -j .rodata $@ $(OUT)/data.bin
	$(ARM)nm $@ > $@.sym
	$(ARM)size -A $@ | grep -E '^\.(text|rodata|data|bss)'

build/snes.bin: snes/main.s snes/sound.inc snes/defs.inc snes/snes.cfg $(GEN)/assets.bin
	$(CC65)/ca65 -g -I snes -I $(GEN) -l build/main.lst snes/main.s -o build/main.o
	$(CC65)/ca65 -g -I snes -I $(GEN) $(GEN)/colcode.s -o build/colcode.o
	$(CC65)/ld65 -C snes/snes.cfg -Ln build/snes.lbl -m build/snes.map build/main.o build/colcode.o -o $@

$(OUT)/stdoom.sfc: $(OUT)/st018.elf build/snes.bin tools/mkrom.py
	$(PYTHON) tools/mkrom.py build/snes.bin $(GEN)/femto_ids.wad $(GEN)/assets.bin $(OUT)/prog.bin $(OUT)/data.bin $@

.PHONY: all
