#!/usr/bin/env python3
"""
mklibc_blob.py - extract the Qwnix libc blob for embedding in cc output.

Reads build/libc_embed.elf (linked at fixed base 0x160000 with
-Wl,--no-gc-sections and a _start stub) and produces user/libc_blob.h:
  - LIBC_BASE, LIBC_FILESZ, LIBC_MEMSZ defines
  - blob[] byte array (the contiguous load image from 0x160000)
  - libc_func[] table: { name, absolute address } for each global F symbol
cc.c includes this header, emits a second PT_LOAD at 0x160000, and
resolves libc calls to their absolute addresses via a new fixup kind.
"""

import struct
import sys
import os

def read_elf(path):
    """Parse an ELF32 and return (phdrs, symtab)."""
    d = open(path, "rb").read()
    if len(d) < 52:
        raise ValueError("not an ELF")
    e_phoff = struct.unpack_from("<I", d, 28)[0]
    e_phentsize = struct.unpack_from("<H", d, 42)[0]
    e_phnum = struct.unpack_from("<H", d, 44)[0]
    e_shoff = struct.unpack_from("<I", d, 32)[0]
    e_shentsize = struct.unpack_from("<H", d, 46)[0]
    e_shnum = struct.unpack_from("<H", d, 48)[0]
    e_shstrndx = struct.unpack_from("<H", d, 50)[0]

    # program headers
    phdrs = []
    for i in range(e_phnum):
        b = e_phoff + i * e_phentsize
        if b + 32 > len(d):
            break
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = \
            struct.unpack_from("<IIIIIIII", d, b)
        if p_type == 1:  # PT_LOAD only
            phdrs.append({
                "off": p_offset, "vaddr": p_vaddr,
                "filesz": p_filesz, "memsz": p_memsz,
                "flags": p_flags
            })

    # section headers + symbol table
    if e_shoff == 0 or e_shnum == 0:
        return phdrs, []
    shdrs = []
    for i in range(e_shnum):
        b = e_shoff + i * e_shentsize
        if b + 40 > len(d):
            break
        sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_align, sh_entsize = \
            struct.unpack_from("<IIIIIIIIII", d, b)
        shdrs.append({
            "type": sh_type, "offset": sh_offset, "size": sh_size,
            "link": sh_link, "entsize": sh_entsize
        })

    # find .symtab and .strtab
    symtab = None
    strtab = None
    for s in shdrs:
        if s["type"] == 2:  # SHT_SYMTAB
            symtab = s
            if s["link"] < len(shdrs):
                strtab = shdrs[s["link"]]
            break

    if not symtab or not strtab:
        return phdrs, []

    # parse symbols
    syms = []
    n = symtab["size"] // symtab["entsize"] if symtab["entsize"] else 0
    for i in range(n):
        b = symtab["offset"] + i * symtab["entsize"]
        if b + 16 > len(d):
            break
        # ELF32 Sym: st_name(4), st_value(4), st_size(4), st_info(1), st_other(1), st_shndx(2)
        st_name, st_value, st_size, st_info, st_other, st_shndx = \
            struct.unpack_from("<IIIBBH", d, b)
        if st_info & 0xF == 2:  # STT_FUNC
            # read name from strtab
            nb = strtab["offset"] + st_name
            if nb >= len(d):
                continue
            end = d.index(b"\0", nb) if b"\0" in d[nb:] else len(d)
            name = d[nb:end].decode("ascii", errors="ignore")
            if name and not name.startswith("."):
                syms.append({"name": name, "value": st_value})

    return phdrs, syms


def build_blob(phdrs, base):
    """Flatten PT_LOAD segments into a contiguous image starting at base."""
    if not phdrs:
        raise ValueError("no PT_LOAD segments")
    # find the extent: min vaddr, max (vaddr+memsz)
    min_va = min(p["vaddr"] for p in phdrs)
    max_va = max(p["vaddr"] + p["memsz"] for p in phdrs)
    if min_va != base:
        raise ValueError(f"lowest PT_LOAD at {hex(min_va)}, expected {hex(base)}")
    blob_len = max_va - base
    blob = bytearray(blob_len)
    for p in phdrs:
        if p["filesz"] > 0:
            # file-backed portion
            if p["off"] + p["filesz"] > 0x100000:  # rough sanity
                raise ValueError("segment offset out of range")
            # copy from the ELF file (we need the file bytes)
            # but we don't have the file here; we'll read it in main
            pass
    return blob, blob_len


def main():
    if len(sys.argv) < 3:
        print("usage: mklibc_blob.py <input.elf> <output.h>", file=sys.stderr)
        sys.exit(1)
    inp, outp = sys.argv[1], sys.argv[2]
    base = 0x160000

    d = open(inp, "rb").read()
    phdrs, syms = read_elf(inp)

    # flatten PT_LOAD segments into the blob
    min_va = min(p["vaddr"] for p in phdrs)
    max_va = max(p["vaddr"] + p["memsz"] for p in phdrs)
    if min_va != base:
        print(f"error: lowest segment at {hex(min_va)}, expected {hex(base)}", file=sys.stderr)
        sys.exit(1)
    blob_len = max_va - base
    blob = bytearray(blob_len)
    file_backed_len = 0
    for p in phdrs:
        off = p["off"]
        va = p["vaddr"]
        fsz = p["filesz"]
        if fsz > 0:
            if off + fsz > len(d):
                print(f"error: segment at {hex(va)} extends past EOF", file=sys.stderr)
                sys.exit(1)
            blob[va - base : va - base + fsz] = d[off : off + fsz]
            # track the file-backed extent (contiguous from base)
            end = (va - base) + fsz
            if end > file_backed_len:
                file_backed_len = end
        # bss (memsz > filesz) is left zero

    # filter symbols: only F (function) globals, no .L* or local labels
    funcs = [s for s in syms if s["value"] >= base]
    funcs.sort(key=lambda s: s["value"])

    # emit header
    with open(outp, "w") as f:
        f.write("/* libc_blob.h - generated by tools/mklibc_blob.py\n")
        f.write(" * Embedded Qwnix libc image (linked at fixed base 0x160000).\n")
        f.write(" * cc.c includes this and emits a second PT_LOAD segment.\n")
        f.write(" */\n\n")
        f.write("#ifndef LIBC_BLOB_H\n")
        f.write("#define LIBC_BLOB_H\n\n")
        f.write(f"#define LIBC_BASE     {hex(base)}\n")
        f.write(f"#define LIBC_FILESZ   {file_backed_len}\n")
        f.write(f"#define LIBC_MEMSZ    {blob_len}\n\n")
        f.write(f"static const unsigned char libc_blob[{file_backed_len}] = {{\n")
        for i in range(0, file_backed_len, 16):
            chunk = blob[i:min(i + 16, file_backed_len)]
            f.write("    " + ", ".join(f"0x{b:02x}" for b in chunk) + ",\n")
        f.write("};\n\n")
        f.write("struct libc_func {\n")
        f.write("    const char *name;\n")
        f.write("    unsigned int addr;\n")
        f.write("};\n\n")
        f.write(f"static const struct libc_func libc_funcs[] = {{\n")
        for s in funcs:
            f.write(f"    {{ \"{s['name']}\", {hex(s['value'])} }},\n")
        f.write("};\n")
        f.write(f"#define N_LIBC_FUNCS {len(funcs)}\n\n")
        f.write("#endif\n")

    print(f"wrote {outp}: {len(funcs)} functions, blob {blob_len} bytes")


if __name__ == "__main__":
    main()