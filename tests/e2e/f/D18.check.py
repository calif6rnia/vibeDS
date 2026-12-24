import sys,numpy as np
from PIL import Image
o=sys.argv[1]; L=lambda n:np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(float)
game=lambda a:a[300:700,480:1260]            # beside the panel, below the second screen
d=lambda a,b:float(np.abs(game(L(a))-game(L(b))).mean())
sat=lambda n:float((game(L(n)).max(2)-game(L(n)).min(2)).mean())
pip=lambda n:L(n)[30:230,990:1240]
bad=0
def t(name,v,ok):
    global bad; print(("ok   " if ok else "FAIL ")+name,round(v,3)); bad|=not ok
run=d("1_run","2_run"); t("picture moves while the panel is open",run,run>0.02)
rs=d("3_standard","4_remaster"); t("Standard against Remaster",rs,rs>max(1.5,run*1.5))
t("colour before",sat("5_before"),sat("5_before")>15)
t("colour at saturation 0",sat("6_grey"),sat("6_grey")<2)
p=float(np.abs(pip("7_pip")-pip("8_nopip")).mean()); t("second screen on and off",p,p>8)
sys.exit(bad)
