# Makes the GBA files for the test of the GBA slot (own data only, no Nintendo logo) in build_logs/fix/x05. Prints the hash that slot_test shows.
import os, struct, sys, zipfile
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../../build_logs/fix/x05'); os.makedirs(out, exist_ok=True)
def game(title, code, marker, seed, size):
    b = bytearray(size); x = seed
    for i in range(0, size, 4): x = (x * 1664525 + 1013904223) & 0xFFFFFFFF; struct.pack_into('<I', b, i, x)
    struct.pack_into('<I', b, 0, 0xEA00002E)                            # b 0xC0
    for i in range(4, 0xA0): b[i] = (i * 7 + 3) & 255                   # own pattern where the logo would be
    b[0xA0:0xAC] = title.encode().ljust(12, b'\0'); b[0xAC:0xB0] = code.encode(); b[0xB0:0xB2] = b'00'; b[0xB2] = 0x96; b[0xB3:0xBE] = bytes(11); b[0xBE:0xC0] = bytes(2)
    b[0xBD] = (-sum(b[0xA0:0xBD]) - 0x19) & 255; struct.pack_into('<I', b, 0xC0, 0xEAFFFFFE)
    b[0x4000:0x4000 + 12] = marker.encode().ljust(12, b'\0'); return b
def h(b):
    x = 2166136261
    for (v,) in struct.iter_unpack('<H', bytes(b[:0x20000]).ljust(0x20000, b'\0')): x = ((x ^ v) * 16777619) & 0xFFFFFFFF
    return x
def w(n, d): open(os.path.join(out, n), 'wb').write(d)
def save(n): return bytes(bytearray(b'DS\0\0' + struct.pack('<I', n)).ljust(0x100, b'\0') + bytes((n * 31 + i * 7 + (i >> 5)) & 255 for i in range(4096))).ljust(32768, b'\xff')
a = game('SLOTTESTONE', 'ZSTE', 'SRAM_V113', 1, 0x20000); b = game('SLOTTESTONE', 'ZSTE', 'SRAM_V113', 2, 0x20000); c = game('SLOTTESTTWO', 'ZTWE', 'SRAM_V113', 3, 0x30000)
w('one.gba', a); w('one_changed.gba', b)                                # same header, other contents
with zipfile.ZipFile(os.path.join(out, 'two.zip'), 'w', zipfile.ZIP_DEFLATED) as z: z.writestr('readme.txt', 'test'); z.writestr('games/two.gba', bytes(c))
with zipfile.ZipFile(os.path.join(out, 'nogame.zip'), 'w') as z: z.writestr('readme.txt', 'test')
d = bytearray(a); d[0xA0] ^= 1; w('badsum.gba', d); d = bytearray(a); d[0xB2] = 0; w('nomark.gba', d); w('short.gba', a[:100])
with open(os.path.join(out, 'big.gba'), 'wb') as f: f.truncate((32 << 20) + 512)
w('import41.sav', save(41)); w('import7_mgba.sav', save(7) + bytes(16)); w('wrong.sav', bytes(1000)); w('flash.sav', bytes(range(256)) * 256)
os.makedirs(os.path.join(out, 'beside'), exist_ok=True); e = game('SLOTTESTTRE', 'ZTRE', 'SRAM_V113', 4, 0x20000); w('beside/three.gba', e); w('beside/three.sav', save(99))
print('one', h(a), 'changed', h(b), 'two', h(c), 'three', h(e), 'title', struct.unpack('<I', a[0xA0:0xA4])[0])
