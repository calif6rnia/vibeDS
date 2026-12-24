# Pixels: the menu tabs of the game stay uncovered while the toolbar is shown; the arrow button is visible next to the inset; the old pill place shows the player.
import sys, numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def L(n): return np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int)
def ck(n,ok,v):
    global bad; print("ok" if ok else "FAIL",n,v); bad|=not ok
f=lambda a,b,r:float((np.abs(a[r]-b[r]).max(2)>30).mean())
m,t=L("b_menu_opened"),L("b2_menu_toolbar")
ck("game menu open: orange page",(np.abs(m[600:640,900:930]-[255,146,0]).max(2)<30).mean()>.5,m[620,915].tolist())
tabs=(slice(8,62),slice(345,1150)); ck("tabs the same with the toolbar shown",f(m,t,tabs)<.12,round(f(m,t,tabs),3))
bar=(slice(200,520),slice(1180,1220)); ck("toolbar drawn beside them",f(m,t,bar)>.5,round(f(m,t,bar),3))
c,d=L("c_tabs_free"),L("d_toolbar_edge"); top=(slice(18,60),slice(480,800))
ck("toolbar on the top edge only when asked",f(c,d,top)>.5,round(f(c,d,top),3))
a=L("a_inset"); g=(np.abs(a[8:52,1035:1107]-[66,255,165]).max(2)<45).mean(); ck("arrow button visible next to the inset",g>.35,round(float(g),3))
w=L("g_wide_buttons"); s=(slice(335,385),slice(580,700)); ck("no pill over the player",f(w,c,s)<.25,round(f(w,c,s),3))
sys.exit(bool(bad))
