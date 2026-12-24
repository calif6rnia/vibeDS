# The game must react to the touch (player walks towards it: ground scrolls), and in the classic shape both screens fill the same 533x400 columns with black borders.
import sys
import numpy as np
from PIL import Image
L=lambda k: np.asarray(Image.open(f'{sys.argv[1]}/{k}.png').convert('RGB')).astype(float)
d,e,f=L('d_game_wide'),L('e_game_walked'),L('f_game_classic')
ground=np.abs(d[640:740,310:560]-e[640:740,310:560]).mean()
# the toolbar stands in the free space right of x=1000
cols=[np.where(f[a:b,:1000].max(2).max(0)>40)[0] for a,b in ((60,390),(410,790))]
sp=[(int(c[0]),int(c[-1])) for c in cols]
print('ground change after touch %.1f'%ground,'lit columns top/bottom',sp)
ok=[('game reacts to the touch',ground>4),('both screens in the same columns',all(abs(a-373)<=2 and abs(b-906)<=2 for a,b in sp))]
for n,v in ok: print('PASS' if v else 'FAIL',n)
sys.exit(not all(v for _,v in ok))
