# Flex font on the finished picture: compares each "on" picture with the original pixels ("off") of the same frozen frame.
import sys,os,numpy as np
from PIL import Image
O=sys.argv[1]; bad=0
def ok(c,m):
    global bad; print(('PASS  ' if c else 'FAIL  ')+m); bad|=not c
def im(n): return np.asarray(Image.open(os.path.join(O,n+'.png')).convert('RGB')).astype(float)
def ink(a,col,bg): d=np.array(bg)-np.array(col); return np.clip(((np.array(bg)-a)@d)/(d@d),0,1)
def pair(n,box,col,bg,scale,name):
    A,B=im(n+'_on'),im(n+'_off'); x0,y0,x1,y1=box; a,b=ink(A[y0:y1,x0:x1],col,bg),ink(B[y0:y1,x0:x1],col,bg)
    r=a.sum()/max(1,b.sum()); ok(abs(r-1)<.12 and b.sum()>300,f'{name}: weight {r:.3f} of the original pixels ({b.sum()/scale**2:.0f} source pixels of ink)')
    ya,xa=np.nonzero(a>.5); yb,xb=np.nonzero(b>.5); d=max(abs(xa.min()-xb.min()),abs(xa.max()-xb.max()),abs(ya.min()-yb.min()),abs(ya.max()-yb.max())); ok(d<=max(1,scale*.3),f'{name}: same place, box differs by {d} px')
    # stems: long full columns of the original keep both edges at one position along their middle part;
    # rows with other ink within two source pixels are left out (the W's inner diagonal would be measured as stem)
    # the W stands on straight strokes that lean inwards to narrow feet, as in the trailer: found by its pixels in the original picture and measured against that slope
    def isW(x,y,x1):
        for X in (x,x1-5*scale):
            for R in ((17,17,17,17,21,21,27,27,17),(17,17,21,21,27,27,17)):
                P=[(int(y+(j+.5)*scale),int(X+(i+.5)*scale),R[j]>>i&1) for j in range(len(R)) for i in range(5)]
                if all(0<=v<b.shape[0] and 0<=u<b.shape[1] and (b[v,u]>.5)==bool(q) for v,u,q in P): return 1 if X==x else -1
        return 0
    L=int(scale*5); n_=0; worst=0; nw=0; lean=0; width=[]
    solid=b>.95
    for x in range(1,b.shape[1]-1):
        if solid[:,x].any() and not (solid[:,x-1]&solid[:,x]).sum()>L//2:
            y=0
            while y<b.shape[0]:
                if solid[y,x]:
                    e=y
                    while e+1<b.shape[0] and solid[e+1,x]: e+=1
                    if e-y+1>=L:
                        w=int(round(scale)); m0,m1=y+int(scale*1.6),e-int(scale*1.6); lo,hi=max(0,x-w),min(b.shape[1],x+2*w)
                        rows=[k for k in range(m0,m1) if b[max(0,k-w):k+w+1,max(0,lo-w):max(lo,x-1)].max(initial=0)<.05 and b[max(0,k-w):k+w+1,min(hi,x+w+1):hi+w].max(initial=0)<.05]
                        if len(rows)>=3: v=a[rows][:,lo:hi].sum(1); c=(a[rows][:,lo:hi]*np.arange(lo,hi)).sum(1)/np.maximum(v,1e-6); side=isW(x,y,x+w)
                        if len(rows)>=3 and side:
                            g=np.polyfit(rows,c,1); nw+=1; lean=max(lean,np.abs(np.polyval(g,rows)-c).max(),abs(g[0]*side*scale*7-.44*scale*7/9)); width.append(v.mean()/scale)
                        elif len(rows)>=3: n_+=1; worst=max(worst,np.ptp(c),np.ptp(v),abs(v.mean()-scale))
                    y=e+1
                else: y+=1
    ok(n_>=1 and worst<.35,f'{name}: {n_} stems, edges and width vary by at most {worst:.2f} px')
    if nw: ok(lean<.45 and min(width)>.82 and max(width)<1.02,f'{name}: {nw} leaning strokes of W, off their line by at most {lean:.2f} px, {min(width):.2f} to {max(width):.2f} source pixels wide')
    part=((a>.1)&(a<.9)).sum()/max(1,(a>.5).sum()); ok(part<.62,f'{name}: {part:.2f} soft edge pixels per full pixel'); return a
def box(n,x0,y0,x1,y1):  # DS screen pixels to picture pixels; the DS screen is as high as the window and centred
    H,W=im(n+'_off').shape[:2]; s=H/192; f=lambda x,y:(int(round((x-128)*s+W/2)),int(round(y*s))); a,b=f(x0,y0),f(x1,y1); return (*a,*b),s
b,s=box('menu',167,80,216,144); pair('menu',b,(0,130,0),(235,251,130),s,'map names, scale %.2f'%s)
# the game may dim this screen behind its "Touch the Screen" prompt, so both colours come from the original pixels; the cursor is left out
b,s=box('name',93,42,127,56); q=im('name_off')[b[1]:b[3],b[0]:b[2]].reshape(-1,3); pair('name',b,tuple(q[q.sum(1).argmin()]),tuple(np.median(q,0)),s,'name entry, scale %.2f'%s)
for n in ('dlg','s30','s40','s56','odd'):
    b,s=box(n,44,138,206,186); pair(n,b,(0,0,0),(251,251,251),s,'dialogue, scale %.2f'%s)
b,s=box('dlg',44,138,206,170); std=ink(im('dlg_std')[b[1]:b[3],b[0]:b[2]],(0,0,0),(251,251,251)); off=ink(im('dlg_off')[b[1]:b[3],b[0]:b[2]],(0,0,0),(251,251,251)); ok(abs(std.sum()/off.sum()-1)<.02,'Standard mode shows the original pixels')
T=[ink(im(f'type_{i}')[b[1]:b[3],b[0]:b[2]],(0,0,0),(251,251,251)) for i in range(1,8)]; sums=[t.sum() for t in T]; grow=sum(sums[i+1]>sums[i]*1.02 for i in range(6)); lost=max((T[i]-T[i+1]).max() for i in range(6))
ok(grow>=2 and lost<.2,f'typed-out text: ink grows in {grow} of 6 steps, letters already there change by at most {lost:.2f}')
# lettering outside of the game's fonts: key caps, and the slash and colon of the clock
A,B=im('name_on'),im('name_off'); W=[]; C=[]
for i in range(10):
    b,s=box('name',5+20*i,90,20+20*i,101); q=B[b[1]:b[3],b[0]:b[2]].reshape(-1,3); col,bg=q[q.sum(1).argmin()],np.median(q,0); u,v=[ink(m[b[1]:b[3],b[0]:b[2]],col,bg) for m in (A,B)]; W.append(u.sum()/v.sum()); C.append(np.abs(u-v).sum()/v.sum())
ok(max(abs(w-1) for w in W)<.15 and min(C)>.03,f'number keys are redrawn: weight {min(W):.2f} to {max(W):.2f} of the pixels, {min(C)*100:.0f} % or more of the ink moved')
for n,z in {'tab 1/A':(57,69,71,83),'tab A with tilde':(77,69,85,79),'tab star':(93,69,105,79),'delete arrow':(222,106,242,118),'return arrow':(216,122,238,135)}.items(): # signs on the shaded tabs and the wide arrows
    b,s=box('name',*z); q=B[b[1]:b[3],b[0]:b[2]].reshape(-1,3); v0,c0=np.unique(q,axis=0,return_counts=True); bg=v0[c0.argmax()]; far=[(np.abs(v-bg).sum()*(c>=30*s*s/4),tuple(v)) for v,c in zip(v0,c0)]; col=max(far)[1]; f=lambda m:np.abs(m[b[1]:b[3],b[0]:b[2]]-np.array(col)).sum(2)<np.abs(m[b[1]:b[3],b[0]:b[2]]-bg).sum(2); u,v=f(A),f(B); ok(.8<u.sum()/v.sum()<1.2 and (u!=v).sum()/v.sum()>.03,f'{n}: redrawn, {u.sum()/v.sum():.2f} of the original size, {(u!=v).sum()/v.sum()*100:.0f} % moved')
b,s=box('clk',196,173,202,183); K=min(('clk','clk2'),key=lambda n: im(n+'_off')[b[1]:b[3],b[0]:b[2]].sum(2).min()); A,B=im(K+'_on'),im(K+'_off')  # the pair in which the blinking colon is lit
for n,(x0,y0,x1,y1) in {'colon':(196,173,202,183),'slash':(199,157,211,173)}.items():
    b,s=box('clk',x0,y0,x1,y1); q=B[b[1]:b[3],b[0]:b[2]]; col=q.reshape(-1,3)[q.reshape(-1,3).sum(1).argmin()]; f=lambda m:(np.abs(m[b[1]:b[3],b[0]:b[2]]-col).sum(2)<60); u,v=f(A),f(B); ok(v.sum()>50 and .7<u.sum()/v.sum()<1.2 and (u!=v).sum()>=4,f'clock {n} ({K}): {u.sum()} full pixels of {v.sum()}, {(u!=v).sum()} changed')
    if n=='colon': h=u.shape[0]//2; t,o=[z[np.ix_(z.any(1),z.any(0))] for z in (u[:h],u[h:])]; ok(t.shape==o.shape and (t!=o).sum()<=2,f'clock colon: both dots alike {t.shape} {o.shape}')
sys.exit(bad)
