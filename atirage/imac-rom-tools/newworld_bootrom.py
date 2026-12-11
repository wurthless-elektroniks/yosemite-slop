#!/usr/bin/env python3
"""Unpack a NewWorld (iMac G3 era) 1 MB boot ROM's Open Firmware image.

usage: newworld_bootrom.py imacboot.u3 outdir [--fcode]

The Open Firmware image is at 0x8000 (0x80000 holds a copy of it; another header at 0x4000 uses
offsets that don't decode with this scheme and is not handled). It starts with a branch over a
0x80-byte header. Header words 0x20/0x24, 0x28/0x2C, 0x38/0x3C and 0x48/0x4C are
(offset, length) pairs relative to the image start; bit 0 of the offset set means LZSS-compressed
(start = offset & ~0x1F, length = compressed length). The ROM's own decompressor (0x82F4 in the
image at 0x8000) is plain Okumura LZSS: 4 KB window cleared to zero, write position 0xFEE,
flag bits LSB first (1 = literal), match = 12-bit absolute window position + (4-bit length + 3).

With --fcode, every FCode image found in the decompressed parts (start1 header, format 08) is
also written out as <part>_<offset>.fc for detok.py, and every Mac OS driver (PEF, 'Joy!peff')
stored after it as a chain of 32-byte b(") ... encode-bytes [encode+] chunks is reassembled
as <part>_<offset>.pef.
"""
import sys, os, struct

def lzss(src):
    win = bytearray(4096); r = 0xFEE; out = bytearray(); p = 0; flags = 0; n = len(src)
    while p < n:
        flags >>= 1
        if not flags & 0x100:
            flags = src[p] | 0xFF00; p += 1
            if p >= n: break
        if flags & 1:
            c = src[p]; p += 1; out.append(c); win[r] = c; r = (r + 1) & 0xFFF
        else:
            if p + 1 >= n: break
            i = src[p] | ((src[p + 1] & 0xF0) << 4); j = (src[p + 1] & 0x0F) + 3; p += 2
            for k in range(j):
                c = win[(i + k) & 0xFFF]; out.append(c); win[r] = c; r = (r + 1) & 0xFFF
    return bytes(out)

def parts(rom, base):
    for slot in (0x20, 0x28, 0x38, 0x48):
        off, ln = struct.unpack('>II', rom[base + slot:base + slot + 8])
        if ln == 0: continue
        if off & 1:
            start = base + (off & ~0x1F)
            yield slot, start, ln, lzss(rom[start:start + ln])
        else:
            yield slot, base + off, ln, rom[base + off:base + off + ln]

def pef_chunks(data):
    """PEF containers stored as FCode string chunks (the 'driver,AAPL,MacOS,PowerPC' property)."""
    a = 0
    while True:
        i = data.find(b'Joy!peff', a)
        if i < 0: return
        p = i - 2; pef = bytearray()
        while data[p] == 0x12:
            n = data[p + 1]; pef += data[p + 2:p + 2 + n]; p += 2 + n
            if data[p:p + 2] != b'\x01\x15': break
            p += 2
            if data[p:p + 2] == b'\x01\x12': p += 2
        if len(pef) > 0x28: yield i, bytes(pef)
        a = i + 8

def fcode_images(data):
    for a in range(len(data) - 8):
        if data[a] == 0xF1 and data[a + 1] == 0x08:
            ln = struct.unpack('>I', data[a + 4:a + 8])[0]
            if 0x100 < ln <= len(data) - a:
                yield a, data[a:a + ln]

if __name__ == '__main__':
    rom = open(sys.argv[1], 'rb').read(); outdir = sys.argv[2]
    os.makedirs(outdir, exist_ok=True)
    for base in (0x8000,):
        for slot, start, ln, data in parts(rom, base):
            name = 'img%05x_slot%02x' % (base, slot)
            open(os.path.join(outdir, name + '.bin'), 'wb').write(data)
            print('%s: ROM 0x%05x, %d bytes stored, %d bytes out' % (name, start, ln, len(data)))
            if '--fcode' in sys.argv:
                for a, fc in fcode_images(data):
                    fn = '%s_%05x.fc' % (name, a)
                    open(os.path.join(outdir, fn), 'wb').write(fc)
                    i = fc.find(b'ATY,Rage'); label = fc[i:i + 16].split(b'\x12')[0] if i >= 0 else b''
                    print('  FCode at 0x%05x, 0x%x bytes  %s' % (a, len(fc), label.decode('latin1')))
                for a, pef in pef_chunks(data):
                    fn = '%s_%05x.pef' % (name, a)
                    open(os.path.join(outdir, fn), 'wb').write(pef)
                    print('  PEF driver at 0x%05x, %d bytes' % (a, len(pef)))
