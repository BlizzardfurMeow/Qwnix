import struct, sys

d = open(sys.argv[1], "rb").read()
def u16(o): return struct.unpack_from("<H", d, o)[0]
def u32(o): return struct.unpack_from("<I", d, o)[0]

print("filesize", len(d))
print("e_type", u16(16), "e_machine", u16(18), "e_entry", hex(u32(24)))
print("e_phoff", u32(28), "e_shoff", u32(32), "e_flags", hex(u32(36)))
print("e_ehsize", u16(40), "e_phentsize", u16(42), "e_phnum", u16(44))
print("e_shentsize", u16(46), "e_shnum", u16(48), "e_shstrndx", u16(50))

phoff, phnum, phes = u32(28), u16(44), u16(42)
for i in range(phnum):
    b = phoff + i * phes
    t, off, va, pa, fs, ms, fl, al = struct.unpack_from("<IIIIIIII", d, b)
    print(f"PH{i}: type={t} off={off} vaddr={hex(va)} filesz={fs} memsz={ms} flags={fl} align={al}")