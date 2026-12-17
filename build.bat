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
set "CFLAGS=-ffreestanding -fno-builtin -march=i486 -mno-sse -mno-sse2 -mno-mmx -O2 -Wall -Wextra -Iinclude"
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
    set "CFLAGS=-target x86-freestanding %CFLAGS%"
    set "LDFLAGS=-target x86-freestanding %LDFLAGS%"
)
del "%TEMP%\mu_cc_test.c" "%TEMP%\mu_cc_test.o" >nul 2>&1

echo [info] compiler: %CC%

echo [NASM] boot\boot1.asm boot\boot2.asm kernel\entry.asm
nasm -fbin -o build\boot1.bin boot\boot1.asm
if errorlevel 1 exit /b 1
nasm -fbin -o build\boot2.bin boot\boot2.asm
if errorlevel 1 exit /b 1
nasm -felf32 -o build\entry.o kernel\entry.asm
if errorlevel 1 exit /b 1
nasm -felf32 -o build\disk_bios.o kernel\disk_bios.asm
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
%CC% %LDFLAGS% -o build\kernel.elf !OBJS! build\entry.o build\disk_bios.o
if errorlevel 1 exit /b 1
%OBJCOPY% -O binary build\kernel.elf build\kernel.bin
if errorlevel 1 exit /b 1

echo [LD] selftest kernel
%CC% %LDFLAGS% -o build\selftest.elf !STOBJS! build\entry.o build\disk_bios.o
if errorlevel 1 exit /b 1
%OBJCOPY% -O binary build\selftest.elf build\selftest.bin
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