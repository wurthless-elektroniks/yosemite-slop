#!/usr/bin/env python3
"""Wraps a statically linked PowerPC ELF file (see link.ld) as a Mach-O
executable that the Mac OS X kernel can start without dyld."""
import struct
import sys

PAGE = 0x1000
BASE = 0x1000           # address of the Mach-O header
HEADER_SPACE = 0x400


def round_page(n):
    return (n + PAGE - 1) & -PAGE


def segment(name, vmaddr, vmsize, fileoff, filesize, prot, sections=()):
    cmd = struct.pack(">II16s8I", 1, 56 + 68 * len(sections), name, vmaddr,
                      vmsize, fileoff, filesize, prot, prot, len(sections), 0)
    for sect, addr, size, offset, flags in sections:
        cmd += struct.pack(">16s16s9I", sect, name, addr, size, offset, 4,
                           0, 0, flags, 0, 0)
    return cmd


def main(elf_path, out_path):
    elf = open(elf_path, "rb").read()
    if elf[:6] != b"\x7fELF\x01\x02" or struct.unpack(">H", elf[18:20])[0] != 20:
        sys.exit("mkmacho: not a 32-bit big-endian PowerPC ELF file")
    entry, phoff = struct.unpack(">II", elf[24:32])
    phnum = struct.unpack(">H", elf[44:46])[0]
    phdrs = [struct.unpack(">8I", elf[phoff + i * 32:phoff + i * 32 + 32]) for i in range(phnum)]
    load = [p for p in phdrs if p[0] == 1]
    if len(load) != 2:
        sys.exit("mkmacho: expected two segments")
    (_, toff, tva, _, tsize, _, _, _), (_, doff, dva, _, dsize, dmem, _, _) = load
    if tva != BASE + HEADER_SPACE or dva % PAGE:
        sys.exit("mkmacho: unexpected layout")

    # The kernel maps whole pages and does not clear the end of the last one,
    # so both segments are padded to a page in the file.
    text_file = round_page(HEADER_SPACE + tsize)
    data_file = round_page(dsize)
    if BASE + text_file > dva:
        sys.exit("mkmacho: segments overlap")

    cmds = [
        segment(b"__PAGEZERO", 0, BASE, 0, 0, 0),
        segment(b"__TEXT", BASE, text_file, 0, text_file, 5,
                [(b"__text", tva, tsize, HEADER_SPACE, 0x80000400)]),
        segment(b"__DATA", dva, round_page(max(dmem, data_file)), text_file, data_file, 7,
                [(b"__data", dva, data_file, text_file, 0)]),
        # LC_UNIXTHREAD, PPC_THREAD_STATE: srr0, srr1, r0-r31, cr, xer, lr, ctr,
        # mq, vrsave. r1 = 0 asks for the default stack.
        struct.pack(">4I", 5, 16 + 160, 1, 40) + struct.pack(">40I", entry, *[0] * 39),
    ]
    body = b"".join(cmds)
    # MH_MAGIC, CPU_TYPE_POWERPC, CPU_SUBTYPE_POWERPC_ALL, MH_EXECUTE, MH_NOUNDEFS
    header = struct.pack(">7I", 0xfeedface, 18, 0, 2, len(cmds), len(body), 1) + body
    if len(header) > HEADER_SPACE:
        sys.exit("mkmacho: load commands are too long")

    out = header.ljust(HEADER_SPACE, b"\0") + elf[toff:toff + tsize]
    out = out.ljust(text_file, b"\0") + elf[doff:doff + dsize]
    out = out.ljust(text_file + data_file, b"\0")
    with open(out_path, "wb") as f:
        f.write(out)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: mkmacho.py ELF MACHO")
    main(*sys.argv[1:])
