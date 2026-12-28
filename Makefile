# aries-shim-play: tiny Linux userland (own PID 1) + pixel game for Xiaomi Mi 2S (aries).
# The phone's stock Linux 3.4 kernel is kept; only the ramdisk is ours.
# Boot is RAM-only: `make boot` -> fastboot -s 433a63de boot build/aries-shim-play.img
#
#   make            build/aries-shim-play.img
#   make preview    run the game on the host and render PNG frames to out/preview/
#   make boot       verify fastboot target is the Mi 2S, then RAM-boot the image

SHELL := /bin/bash
NDK ?= $(HOME)/Library/Android/sdk/ndk/28.2.13676358
ifndef TOOLCHAIN
TOOLCHAIN := $(firstword $(wildcard $(NDK)/toolchains/llvm/prebuilt/darwin-x86_64/bin \
                                    $(NDK)/toolchains/llvm/prebuilt/linux-x86_64/bin))
endif
ifeq ($(TOOLCHAIN),)
$(error NDK LLVM toolchain not found; pass TOOLCHAIN=/path/to/llvm/bin)
endif

DEV_CC   := $(TOOLCHAIN)/clang
READELF  := $(TOOLCHAIN)/llvm-readelf
OBJDUMP  := $(TOOLCHAIN)/llvm-objdump
HOST_CC  := clang
PYTHON   := python3
SERIAL   ?= 433a63de       # override: make SERIAL=<your-serial> boot

ARCH         := --target=armv7a-none-eabi -mcpu=cortex-a15 -mgeneral-regs-only -marm
DEV_CFLAGS   := $(ARCH) -ffreestanding -nostdinc -fno-builtin -fno-stack-protector \
                -fno-pic -fno-pie -DARIES_FREESTANDING -O2 -Wall -Wextra -Werror -std=gnu11
DEV_LDFLAGS  := $(ARCH) -fuse-ld=lld -nostdlib -static -Wl,-Ttext=0x10000 \
                -Wl,--build-id=none -Wl,-z,max-page-size=4096

BUILD := build
SRC   := src
DEV_SRCS  := $(SRC)/start.S $(SRC)/main.c $(SRC)/evdev.c $(SRC)/fb.c $(SRC)/game.c $(SRC)/diag.c $(SRC)/util.c
HOST_SRCS := tests/preview.c $(SRC)/fb.c $(SRC)/game.c

all: $(BUILD)/aries-shim-play.img

$(BUILD)/init: $(DEV_SRCS) $(SRC)/font.h $(SRC)/io.h $(SRC)/fb.h $(SRC)/game.h $(SRC)/input.h $(SRC)/evdev.h $(SRC)/diag.h | $(BUILD)
	$(DEV_CC) $(DEV_CFLAGS) $(DEV_SRCS) -o $@ $(DEV_LDFLAGS)
	@echo "init: $$(wc -c < $@ | tr -d ' ') bytes"; $(READELF) -h $@ | grep -E 'Machine|Flags|Entry'

$(BUILD)/kernel.bin: ref/stock-boot.img tools/extract_stock.py | $(BUILD)
	$(PYTHON) tools/extract_stock.py $< -o $@

$(BUILD)/initramfs.cpio.gz: $(BUILD)/init tools/mkinitramfs.py
	$(PYTHON) tools/mkinitramfs.py $(BUILD)/init -o $@

$(BUILD)/aries-shim-play.img: $(BUILD)/kernel.bin $(BUILD)/initramfs.cpio.gz tools/pack_boot.py
	$(PYTHON) tools/pack_boot.py --kernel $(BUILD)/kernel.bin --ramdisk $(BUILD)/initramfs.cpio.gz -o $@

$(BUILD)/preview: $(HOST_SRCS) $(SRC)/font.h $(SRC)/fb.h $(SRC)/game.h $(SRC)/input.h | $(BUILD)
	$(HOST_CC) -O2 -Wall -Wextra -Werror -o $@ $(HOST_SRCS)

$(BUILD)/diag_preview: tests/diag_preview.c $(SRC)/diag.c $(SRC)/fb.c $(SRC)/font.h $(SRC)/diag.h $(SRC)/fb.h | $(BUILD)
	$(HOST_CC) -O2 -Wall -Wextra -Werror -o $@ tests/diag_preview.c $(SRC)/diag.c $(SRC)/fb.c

preview: $(BUILD)/preview $(BUILD)/diag_preview
	mkdir -p out/preview
	$(BUILD)/diag_preview out/preview/diag.ppm
	$(BUILD)/preview out/preview 1500 1 10 150 400 800 1400
	$(PYTHON) tools/ppm2png.py out/preview/*.ppm

$(BUILD):
	mkdir -p $(BUILD)

disasm: $(BUILD)/init
	$(OBJDUMP) -d $< | sed -n '1,30p'

fastboot-mode:
	adb -s $(SERIAL) reboot bootloader

check-fastboot:
	@out=$$(fastboot -s $(SERIAL) getvar product 2>&1); \
	if echo "$$out" | grep -q 'MSM8960'; then echo "fastboot target OK: $$out" | tail -1; \
	else echo "REFUSE: fastboot -s $(SERIAL) product is not MSM8960"; echo "$$out"; exit 1; fi

boot: $(BUILD)/aries-shim-play.img check-fastboot
	fastboot -s $(SERIAL) boot $(BUILD)/aries-shim-play.img

clean:
	rm -rf $(BUILD) out/preview

.PHONY: all preview disasm fastboot-mode check-fastboot boot clean
