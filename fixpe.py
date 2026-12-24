#!/usr/bin/env python3
"""Патч PE-заголовка EFI-бинарника: objcopy из Debian не заполняет
SectionAlignment/FileAlignment/SizeOfImage/SizeOfHeaders."""
import struct, sys

def fix(path):
    d = bytearray(open(path, 'rb').read())
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    optsz = struct.unpack_from('<H', d, pe + 20)[0]
    opt = pe + 24
    secalign = 0x1000
    filealign = 0x200
    # найдём первую секцию
    sec = opt + optsz
    maxend = 0
    firstraw = None
    for i in range(nsec):
        o = sec + i * 40
        vsize, vaddr, rawsize, rawptr = struct.unpack_from('<IIII', d, o + 8)
        end = (vaddr + max(vsize, rawsize) + secalign - 1) // secalign * secalign
        maxend = max(maxend, end)
        if firstraw is None or rawptr < firstraw:
            firstraw = rawptr
    struct.pack_into('<I', d, opt + 32, secalign)   # SectionAlignment
    struct.pack_into('<I', d, opt + 36, filealign)  # FileAlignment
    struct.pack_into('<I', d, opt + 56, maxend)     # SizeOfImage
    struct.pack_into('<I', d, opt + 60, firstraw)   # SizeOfHeaders
    struct.pack_into('<H', d, opt + 0x44, 10)       # Subsystem = EFI_APPLICATION
    open(path, 'wb').write(d)
    print('fixed %s: SizeOfImage=0x%x SizeOfHeaders=0x%x' % (path, maxend, firstraw))

if __name__ == '__main__':
    fix(sys.argv[1])
