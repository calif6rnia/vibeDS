# Measures shadow (picture with panel / same frozen game frame), rounded corners and free space around the toolbar and side panel.
import sys
import numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
L=lambda n: np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(float)@np.array([.2126,.7152,.0722])
def ck(name,ok,txt):
    global bad; bad|=not ok; print('PASS' if ok else 'FAIL',name,txt)
g=L('game')
def ratio(a,s): return float(np.median(a[s]/np.maximum(g[s],1)))
def shadow(n,a,below,left):
    dark='dark' in n; near=below[4:9]; far=below[-1]
    ck(n+' shadow',.5<min(near)<(.80 if dark else .88),f'{100-100*np.mean(near):.0f}% darker just below')
    st=np.abs(np.diff(below[2:])).max()
    ck(n+' soft',st<.06 and far>.985 and np.mean(near)+.05<np.mean(below[18:24]),f'largest step per px {st:.3f}, gone after {next((i for i,v in enumerate(below) if v>.98),-1)} px')
    ck(n+' depth',np.mean(below[8:14])<np.mean(left[8:14])-.02,f'8-13 px out: {np.mean(below[8:14]):.2f} below, {np.mean(left[8:14]):.2f} beside: light comes from above')
for n in('bar_light','bar_dark'):
    a=L(n); X0,X1,Y0,Y1=475,805,14,64
    ck(n+' floats',abs(ratio(a,np.s_[2:4,100:300])-1)<.01 and abs(ratio(a,np.s_[30:50,820+30:1000])-1)<.01 and Y0>=10,'game untouched around it, 14 px from the top edge')
    shadow(n,a,[ratio(a,np.s_[Y1+1+i:Y1+2+i,520:760]) for i in range(50)],[ratio(a,np.s_[33:45,X0-2-i:X0-1-i]) for i in range(40)])
    # a round end: at the corner of the bounding box the game shows (only shadowed), at half height the glass
    c=ratio(a,np.s_[Y0:Y0+4,X0:X0+6]); m=np.abs(a-g)[36:42,X0+4:X0+10].mean()
    ck(n+' round',c<=1.01 and m>4,f'corner shows the game x{c:.2f}, middle of the end differs by {m:.0f}')
for n in('side_light','side_dark'):
    a=L(n); X0,Y1=839,697
    left=[ratio(a,np.s_[300:600,X0-3-i:X0-2-i]) for i in range(60)]
    near=np.mean(left[1:5]); st=np.abs(np.diff(left[1:])).max()
    ck(n+' shadow',near<(.80 if 'dark' in n else .92) and left[-1]>.99 and st<.08,f'{100-100*near:.0f}% darker beside it, largest step {st:.3f}, gone after {next(i for i,v in enumerate(left) if v>.98)} px')
    # corner radius from the outline of the lower left corner: game (shadowed) outside, glass inside
    c=[ratio(a,np.s_[Y1-3:Y1,X0:X0+3])]; inn=np.abs(a-g)[Y1-14:Y1-10,X0+14:X0+18].mean()
    ck(n+' round',c[0]<1.01 and inn>10,f'corner shows the game x{c[0]:.2f}, 14 px in differs by {inn:.0f}')
    gaps=[ratio(a,np.s_[y:y+3,1000:1100]) for y in(80,134)]; pan=np.abs(a-g)[45:60,1100:1120].mean()
    ck(n+' separate',max(gaps)<1.02,f'the game shows between header, tabs and page x{gaps[0]:.2f} x{gaps[1]:.2f}')
sys.exit(int(bad))
