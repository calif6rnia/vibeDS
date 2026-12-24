# Gives the ROM a retail style game code so that emulators attach save memory, then repairs the header checksum.
import sys, struct
p = sys.argv[1]; d = bytearray(open(p, 'rb').read())
d[0:12] = b'SAVETEST'.ljust(12, b'\0'); d[12:16] = b'DLST'; d[16:18] = b'DL'
c = 0xFFFF
for b in d[:0x15E]:
    c ^= b
    for _ in range(8): c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
struct.pack_into('<H', d, 0x15E, c); open(p, 'wb').write(d); print('header marked, crc %04X' % c)
