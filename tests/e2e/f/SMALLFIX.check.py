import sys,re
import numpy as np
from PIL import Image
O=sys.argv[1]; bad=0; log=open(O+'/SMALLFIX.log',encoding='utf8').read()
m=re.search(r'RECT.*= RECT resume ([\d,]+) reset ([\d,]+) folder ([\d,]+)',log); R={n:[int(v) for v in m[i+1].split(',')] for i,n in enumerate(('btn_resume','btn_reset','btn_folder'))}
def L(f): return np.asarray(Image.open(f'{O}/{f}.png').convert('RGB')).astype(float)
def fill(a,r):                                  # the button's own colour: beside the text, on the middle line of the left end
    x,y,w,h=r; return a[y+h//2-4:y+h//2+4,x+6:x+10].mean((0,1))
for t in ('light','dark'):
    n=L(t+'_normal')
    for b,r in R.items():
        c=[fill(a,r) for a in (n,L(f'{t}_{b}_hover'),L(f'{t}_{b}_press'))]; hov=np.abs(c[1]-c[0]).max(); prs=np.abs(c[2]-c[1]).max(); ok=prs>=14 and prs>hov*1.2; bad|=not ok
        print('ok  ' if ok else 'FAIL',t,b,f'normal to hover {hov:.0f}, hover to pressed {prs:.0f} of 255')
sys.exit(bad)
