@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

if not exist build mkdir build

rem ---------------------------------------------------------------------------
rem Pick a compiler: prefer i686-elf-gcc; if it cannot actually run
rem (an incomplete install is missing its cc1 backend), fall back to
rem "zig cc", which also targets bare-metal i386 ELF.
rem ---------------------------------------------------------------------------
set "CC=i686-elf-gcc"
set "TARGET="
rem -Wno-overflow: clang 16 assumes signed arithmetic cannot overflow and
rem emits ud1 for the check; that trap fires on real wraparound (e.g.
rem strlen on a >2GB string), so the warning is silenced and the trap
rem suppressed. (i686-elf-gcc does not wrap-assume and needs neither.)
set "CFLAGS=-ffreestanding -fno-builtin -march=i486 -mno-sse -mno-sse2 -mno-mmx -O2 -Wall -Wextra -Wno-overflow -Iinclude"
set "LDFLAGS=-nostdlib -T linker.ld"

rem objcopy: prefer zig (works regardless of which compiler produced the ELF)
set "OBJCOPY=zig objcopy"
where zig >nul 2>&1
if errorlevel 1 (
    if exist "C:\Program Files\zig\zig.exe" (set "OBJCOPY="C:\Program Files\zig\zig.exe" objcopy") else (set "OBJCOPY=i686-elf-objcopy")
)

echo int x(void){return 0;} > "%TEMP%\mu_cc_test.c"
%CC% -ffreestanding -c "%TEMP%\mu_cc_test.c" -o "%TEMP%\mu_cc_test.o" >nul 2>&1
if errorlevel 1 (
    echo [info] i686-elf-gcc is not usable; trying zig cc
    set "CC=zig cc"
    where zig >nul 2>&1
    if errorlevel 1 (
        if exist "C:\Program Files\zig\zig.exe" (set "CC="C:\Program Files\zig\zig.exe" cc") else (
            echo [error] No working compiler found.
            echo         Install a complete i686-elf-gcc or zig and re-run.
            exit /b 1
        )
    )
    set "TARGET=-target x86-freestanding"
    rem !TARGET! (delayed expansion) is required inside this block: plain
    rem %TARGET% expands at parse time, before the set above runs, which
    rem would leave CFLAGS/LDFLAGS without -target (zig would then target
    rem the native x86_64 and reject -march=i486).
    set "CFLAGS=!TARGET! %CFLAGS%"
    set "LDFLAGS=!TARGET! %LDFLAGS%"
)
del "%TEMP%\mu_cc_test.c" "%TEMP%\mu_cc_test.o" >nul 2>&1

echo [info] compiler: %CC%

rem ---------------------------------------------------------------------------
rem Userspace programs: static ELF32 executables for /bin. Freestanding,
rem linked at the fixed base 0x100000 by user\linker.ld; the kernel's ELF
rem loader places segments at their link-time addresses. Built BEFORE the
rem kernel so kernel\userblobs.asm can incbin them.
rem ---------------------------------------------------------------------------
echo [USER] user programs
rem -g0: no debug sections. The kernel incbins every user ELF whole, so
rem debug info would bloat kernel.elf past the 0xA0000 ISA-hole limit.
rem -ffunction-sections/-fdata-sections + --gc-sections below: every
rem tool links the whole of ulib.o/libc.o, and the kernel image grows by
rem the sum of all tool ELFs - garbage-collecting unreferenced functions
rem keeps that sum (and both kernels) well under the ISA-hole limit as
rem /bin grows.
set "UFLAGS=%CFLAGS% -Iuser -Ibuild -g0 -ffunction-sections -fdata-sections"
rem %TARGET% must be here too: without it, zig cc links for the NATIVE
rem Windows target (lld-link / COFF) and rejects the ELF objects.
rem -z max-page-size=16: lld defaults to 4 KiB segment file-offset
rem alignment, which pads every tool ELF with ~4 KB of dead space before
rem .text (the kernel incbins the whole file). With 16-byte alignment the
rem first LOAD sits right after the program headers - hello.elf drops from
rem 4652 to 812 bytes. The kernel loader reads segments by raw p_offset
rem (proc.c), so unaligned file offsets are fine.
set "ULFLAGS=%TARGET% -nostdlib -T user\linker.ld -Wl,--gc-sections -Wl,-z,max-page-size=16"
nasm -felf32 -o build\ustart.o user\start.asm
if errorlevel 1 exit /b 1
%CC% %UFLAGS% -c user\ulib.c -o build\ulib.o
if errorlevel 1 (
    echo [error] user compile failed: user\ulib.c
    exit /b 1
)
%CC% %UFLAGS% -c user\libc.c -o build\libc.o
if errorlevel 1 (
    echo [error] user compile failed: user\libc.c
    exit /b 1
)

rem Build the libc blob for cc embedding: fixed-base ELF at 0x160000 with
rem a _start stub and --no-gc-sections so all libc code is preserved.
echo [BLOB] build libc blob for cc
if not exist user mkdir user 2>nul
nasm -felf32 -o build\libc_stub.o user\libc_stub.asm
if errorlevel 1 (
    echo [error] blob compile failed: user\libc_stub.asm
    exit /b 1
)
%CC% %TARGET% -nostdlib "-Wl,--no-gc-sections" -T user\libc_embed.ld -o build\libc_embed.elf build\libc_stub.o build\libc.o
if errorlevel 1 (
    echo [error] blob link failed
    exit /b 1
)
python -I tools\mklibc_blob.py build\libc_embed.elf user\libc_blob.h
if errorlevel 1 (
    echo [error] blob extraction failed
    exit /b 1
)

for %%p in (hello probe echo cat ls wc grep head tail sort uniq tr rev seq cmp tee find forktest exectest envtest mkdir rmdir touch rm cp mv uname date df chmod chown cc libctest) do (
    %CC% %UFLAGS% -c user\%%p.c -o build\%%p.o
    if errorlevel 1 (
        echo [error] user compile failed: user\%%p.c
        exit /b 1
    )
    %CC% %ULFLAGS% -o build\%%p.elf build\ustart.o build\ulib.o build\libc.o build\%%p.o
    if errorlevel 1 (
        echo [error] user link failed: %%p
        exit /b 1
    )
)

rem ---------------------------------------------------------------------------
rem QEMU's ISA hole: plain stores above 0xA0000 (640 KiB) go to the VGA
rem / ROM devices, not RAM - so the kernel image, its .bss and the kernel
rem stack must all stay below 0xA0000. Abort the build if they don't.
rem ---------------------------------------------------------------------------
set "OD=objdump"
if exist "C:\MinGW\bin\objdump.exe" set "OD=C:\MinGW\bin\objdump.exe"

echo [NASM] boot\boot1.asm boot\boot2.asm kernel\entry.asm
nasm -fbin -o build\boot1.bin boot\boot1.asm
if errorlevel 1 exit /b 1
nasm -fbin -o build\boot2.bin boot\boot2.asm
if errorlevel 1 exit /b 1
nasm -felf32 -o build\entry.o kernel\entry.asm
if errorlevel 1 exit /b 1
nasm -felf32 -o build\disk_bios.o kernel\disk_bios.asm
if errorlevel 1 exit /b 1
nasm -felf32 -o build\proc_asm.o kernel\proc_asm.asm
if errorlevel 1 exit /b 1
nasm -felf32 -o build\userblobs.o kernel\userblobs.asm
if errorlevel 1 exit /b 1

echo [CC] kernel sources
set "OBJS="
set "STOBJS="
for %%f in (kernel\*.c) do (
    %CC% %CFLAGS% -c "%%f" -o "build\%%~nf.o"
    if errorlevel 1 (
        echo [error] compile failed: %%f
        exit /b 1
    )
    set "OBJS=!OBJS! build\%%~nf.o"

    %CC% %CFLAGS% -DSELFTEST -c "%%f" -o "build\st_%%~nf.o"
    if errorlevel 1 (
        echo [error] selftest compile failed: %%f
        exit /b 1
    )
    set "STOBJS=!STOBJS! build\st_%%~nf.o"
)

echo [LD] kernel
%CC% %LDFLAGS% -o build\kernel.elf !OBJS! build\entry.o build\disk_bios.o build\proc_asm.o build\userblobs.o
if errorlevel 1 exit /b 1
%OBJCOPY% -O binary build\kernel.elf build\kernel.bin
if errorlevel 1 exit /b 1

echo [LD] selftest kernel
%CC% %LDFLAGS% -o build\selftest.elf !STOBJS! build\entry.o build\disk_bios.o build\proc_asm.o build\userblobs.o
if errorlevel 1 exit /b 1
%OBJCOPY% -O binary build\selftest.elf build\selftest.bin
if errorlevel 1 exit /b 1

echo [CHK] kernel fits below 0xA0000 (QEMU ISA hole)
%OD% -t build\kernel.elf > build\symbols.txt
%OD% -t build\selftest.elf >> build\symbols.txt
python -I tools\check_layout.py build\symbols.txt
if errorlevel 1 exit /b 1

echo [IMG] qwnix.img
python tools\mkimage.py qwnix.img build\boot1.bin build\boot2.bin build\kernel.bin
if errorlevel 1 exit /b 1
echo [IMG] selftest.img
python tools\mkimage.py selftest.img build\boot1.bin build\boot2.bin build\selftest.bin
if errorlevel 1 exit /b 1

rem old multiboot binaries are obsolete now that we boot from the image
del qwnix.bin selftest.bin >nul 2>&1

echo.
echo Build OK:
echo   qwnix.img  - run: qemu-system-i386 -hda qwnix.img
echo   selftest.img  - run: qemu-system-i386 -display none -serial stdio -hda selftest.img