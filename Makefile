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

# Userspace programs: static ELF32 for /bin, linked at the fixed base
# 0x100000 (user/linker.ld). Built before the kernel so kernel/userblobs.asm
# can incbin them. Each program links user/ulib.c (shared helpers).
USER_PROGS := hello probe echo cat ls wc grep head tail \
              mkdir rmdir touch rm cp mv uname date df
UFALAGS    := $(TARGET) -nostdlib -T user/linker.ld

KERN_OBJS := build/entry.o build/disk_bios.o build/proc_asm.o build/userblobs.o \
             $(patsubst kernel/%.c,build/%.o,$(KERN_SRCS))
ST_OBJS   := build/entry.o build/disk_bios.o build/proc_asm.o build/userblobs.o \
             $(patsubst kernel/%.c,build/st_%.o,$(KERN_SRCS))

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

build/proc_asm.o: kernel/proc_asm.asm | build
	nasm -felf32 -o $@ $<

build/ustart.o: user/start.asm | build
	nasm -felf32 -o $@ $<

build/userblobs.o: kernel/userblobs.asm $(foreach p,$(USER_PROGS),build/$(p).elf) | build
	nasm -felf32 -o $@ $<

build/ulib.o: user/ulib.c user/ulib.h user/qwnix.h | build
	$(CC) $(CFLAGS) -Iuser -c $< -o $@

# Explicit per-program rules (the build/%.o: kernel/%.c pattern rule below
# must not claim user objects - two pattern rules would compete for them).
define USER_PROG_RULE
build/$(1).o: user/$(1).c user/qwnix.h user/ulib.h | build
	$$(CC) $$(CFLAGS) -Iuser -c user/$(1).c -o build/$(1).o
endef
$(foreach p,$(USER_PROGS),$(eval $(call USER_PROG_RULE,$(p))))

build/%.elf: build/ustart.o build/ulib.o build/%.o user/linker.ld
	$(CC) $(UFALAGS) -o $@ build/ustart.o build/ulib.o build/$*.o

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