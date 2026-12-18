#!/usr/bin/env python3
"""Qwnix kernel layout guard.

QEMU's ISA hole: plain CPU stores to addresses >= 0xA0000 (the 640 KiB
to 1 MiB region) land on the VGA / option-ROM devices, not on RAM, so
the kernel image, its .bss and the kernel stack must all stay below
0xA0000. This script parses `objdump -t` output for the linked kernel
ELFs and fails if stack_top or __bss_end crosses that line.

Usage: check_layout.py symbols.txt...   (one or more objdump -t files)
"""

import re
import sys


def main(argv):
    if len(argv) < 2:
        print("usage: check_layout.py <objdump -t file>...", file=sys.stderr)
        return 2

    bad = []
    ok_lines = []
    for path in argv[1:]:
        text = open(path).read()
        # objdump -t lines: "<addr> <flags> <sec> <size> <name>", e.g.
        # "00038af4 l     .bss 00000000 stack_bottom"
        pairs = re.findall(
            r"^([0-9a-f]{8})\s+\w\s+\.\S+\s+[0-9a-f]{8}\s+(\w+)$",
            text, re.M)
        m = {name: int(a, 16) for a, name in pairs}
        for name in ("stack_top", "__bss_end"):
            v = m.get(name)
            if v is None:
                print("error: %s: symbol %s not found" % (path, name),
                      file=sys.stderr)
                return 2
            if v >= 0xA0000:
                bad.append("%s: %s=%#x" % (path, name, v))
        ok_lines.append("%s: stack_top=%#x __bss_end=%#x"
                        % (path, m["stack_top"], m["__bss_end"]))

    for line in ok_lines:
        print("[ok] below 0xA0000: " + line)
    if bad:
        print("[error] kernel layout above 0xA0000 (QEMU ISA hole):")
        for b in bad:
            print("  " + b)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))