# X05: the files next to the GBA games are untouched, the saves are in the app's own folder with the right contents, and the pictures show the page
import glob, os, struct, subprocess, sys
import numpy as np
from PIL import Image
o = sys.argv[1]; here = os.path.dirname(os.path.abspath(__file__)); fx = os.path.join(here, '../../../../build_logs/fix/x05'); bad = 0
def ok(c, t):
    global bad; print(('ok   ' if c else 'FAIL ') + t); bad |= not c
want = {'badsum.gba', 'beside', 'big.gba', 'flash.sav', 'import41.sav', 'import7_mgba.sav', 'nogame.zip', 'nomark.gba', 'one.gba', 'one_changed.gba', 'short.gba', 'two.zip', 'wrong.sav'}
ok(set(os.listdir(fx)) == want and set(os.listdir(fx + '/beside')) == {'three.gba', 'three.sav'}, 'nothing was written next to the GBA files')
def count(p): b = open(p, 'rb').read(); return (struct.unpack('<I', b[4:8])[0] if b[:2] == b'DS' else 0, len(b))
def pattern(p): b = open(p, 'rb').read(); n = count(p)[0]; return all(b[0x100 + i] == (n * 31 + i * 7 + (i >> 5)) & 255 for i in range(4096))
ok(count(fx + '/beside/three.sav') == (99, 32768), 'the save beside the third game is unchanged')
s = {os.path.basename(p): count(p) for p in glob.glob(o + '/data/saves/gba/*')}; print(s)
one = [p for p in glob.glob(o + '/data/saves/gba/ZSTE_*.sav') if count(p)[0] == 7]; tre = glob.glob(o + '/data/saves/gba/ZTRE_*.sav')
ok(len(one) == 1 and count(one[0])[1] == 32768 and pattern(one[0]), 'imported save of the first game: 7, whole pattern, 32 KB without the clock data')
ok(len(one) == 1 and os.path.exists(one[0] + '.bak1') and count(one[0] + '.bak1')[0] == 41 and any(count(p)[0] == 3 for p in glob.glob(one[0] + '.bak*')), 'the replaced saves 41 and 3 are kept as backups')
ok(len(tre) == 1 and count(tre[0]) == (100, 32768) and pattern(tre[0]), 'the third game saved 100 in the own folder')
ok(not glob.glob(o + '/data/saves/gba/*.tmp'), 'no temporary files left')
for n in ('system_pending', 'game', 'ram', 'changed', 'rumble', 'system_rumble', 'details', 'sheet', 'town'):
    p = o + '/' + n + '.png'; ok(os.path.exists(p) and np.asarray(Image.open(p).convert('L')).std() > 8, n + '.png has contents')
sys.exit(bad)
