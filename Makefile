# Qwnix - Linux/WSL (or any system with nasm + qemu + python3)
#
# Compiler selection: prefers i686-elf-gcc; falls back to "zig cc"
# (bare-metal i386 ELF) when i686-elf-gcc is unavailable.

KERN_SRCS := $(wildcard kernel/*.c)

HAVE_GCC := $(shell command -v i686-elf-gcc 2>/dev/null)
ifneq ($(HAVE_GCC),)
  CC      := i686-elf-gcc
  TARGET  :=
else
  CC      := zig cc
  TARGET  := -target x86-freestanding
endif

OBJCOPY := zig objcopy

ARCHFLAGS := -march=i486 -mno-sse -mno-sse2 -mno-mmx
CFLAGS    := $(TARGET) -ffreestanding -fno-builtin $(ARCHFLAGS) -O2 -Wall -Wextra -Iinclude
LDFLAGS   := $(TARGET) -nostdlib -T linker.ld

KERN_OBJS := build/entry.o build/disk_bios.o $(patsubst kernel/%.c,build/%.o,$(KERN_SRCS))
ST_OBJS   := build/entry.o build/disk_bios.o $(patsubst kernel/%.c,build/st_%.o,$(KERN_SRCS))

all: qwnix.img

build:
	mkdir -p build

build/boot1.bin: boot/boot1.asm | build
	nasm -fbin -o $@ $<

build/boot2.bin: boot/boot2.asm | build
	nasm -fbin -o $@ $<

build/entry.o: kernel/entry.asm | build
	nasm -felf32 -o $@ $<

build/disk_bios.o: kernel/disk_bios.asm | build
	nasm -felf32 -o $@ $<

build/%.o: kernel/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/st_%.o: kernel/%.c | build
	$(CC) $(CFLAGS) -DSELFTEST -c $< -o $@

build/kernel.elf: $(KERN_OBJS)
	$(CC) $(LDFLAGS) -o $@ $(KERN_OBJS)

build/kernel.bin: build/kernel.elf
	$(OBJCOPY) -O binary $< $@

build/selftest.elf: $(ST_OBJS)
	$(CC) $(LDFLAGS) -o $@ $(ST_OBJS)

build/selftest.bin: build/selftest.elf
	$(OBJCOPY) -O binary $< $@

qwnix.img: build/boot1.bin build/boot2.bin build/kernel.bin
	python3 tools/mkimage.py $@ build/boot1.bin build/boot2.bin build/kernel.bin

selftest.img: build/boot1.bin build/boot2.bin build/selftest.bin
	python3 tools/mkimage.py $@ build/boot1.bin build/boot2.bin build/selftest.bin

run: qwnix.img
	qemu-system-i386 -hda $<

test: selftest.img
	qemu-system-i386 -display none -serial stdio -hda $<

clean:
	rm -rf build qwnix.img selftest.img qwnix.bin selftest.bin

.PHONY: all run test clean