import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]; I={n:img(O,n+'.png') for n in ('rest','hover','pressed','focus','tab_hover','tab_selected')}
def cut(n,x,y,w,h,m=6): return I[n][y-m:y+h+m,x-m:x+w+m]
B=(1106,182,130,36); T=(284,105,84,38)
for a,b in (('rest','hover'),('hover','pressed'),('rest','pressed'),('rest','focus')): v=share(cut(a,*B),cut(b,*B),3); ok(v>4,f'button {a} / {b}: {v:.1f} % of its pixels differ')
for a,b in (('rest','tab_hover'),('rest','tab_selected'),('tab_hover','tab_selected')): v=share(cut(a,*T),cut(b,*T),3); ok(v>1,f'tab {a} / {b}: {v:.1f} % of its pixels differ')
done()
