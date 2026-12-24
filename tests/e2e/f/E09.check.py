# The save file of the app after the import and one more boot must equal, byte for byte, what stock melonDS writes after one more boot.
import sys, os, glob, struct
o = sys.argv[1]; R = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../../..')) + '/build-stock/x/'; bad = 0
def need(ok, t):
    global bad; print(('ok   ' if ok else 'FAIL ') + t); bad |= not ok
rd = lambda p: open(p, 'rb').read(); cnt = lambda b: struct.unpack_from('<I', b, 0x108)[0] if b[0x100:0x107] == b'DUOSAVE' else None
src, ref = rd(R + 'stock_game.sav'), rd(R + 'stock_next.sav'); f = glob.glob(o + '/data/saves/*.sav'); need(len(f) == 1, f'save files: {[os.path.basename(x) for x in f]}')
if bad: sys.exit(1)
b = rd(f[0]); print('sizes', len(src), len(ref), len(b), 'boot counters: melonDS file', cnt(src), 'melonDS next', cnt(ref), 'here', cnt(b))
need(cnt(src) == 2 and cnt(b) == 3, 'the program read the melonDS save and counted on from it'); need(b == ref, f'all {len(b)} bytes equal to stock melonDS after the same boot'); need(b != src, 'control: the imported file itself is different')
sys.exit(bad)
