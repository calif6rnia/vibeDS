# In-between tones across outlines. A crossing: at least 5 pixels of flat background, then at least 7 pixels of something else, along a row or a column.
import numpy as np
def crossings(a,isbg,box=None,least=60):
    """a HxWx3 float, isbg HxW bool. Returns (tones per crossing, dark flags, places)"""
    out=[]; dark=[]; where=[]
    if box: x0,y0,x1,y1=box; a=a[y0:y1,x0:x1]; isbg=isbg[y0:y1,x0:x1]
    for tr in (0,1):
        A=a.transpose(1,0,2) if tr else a; S=isbg.T if tr else isbg
        for fl in (0,1):
            B=A[:,::-1] if fl else A; T=S[:,::-1] if fl else S; H,W=T.shape
            m=np.ones((H,W-14),bool)
            for k in range(5): m&=T[:,k:W-14+k]
            for k in range(5,13): m&=~T[:,k:W-14+k]
            for y,x in zip(*np.nonzero(m)):
                bg=B[y,x+2:x+5].mean(0); p=B[y,x+5:x+12]; fg=np.median(p[3:7],axis=0); v=fg-bg; l=v@v
                if l<least*least: continue
                t=((p-bg)@v)/l; n=0
                for q in t:
                    if q>=.94: break
                    n+=q>.05
                lum=lambda c:c@np.array([.299,.587,.114])
                dark.append(lum(p[:3].T.T).min()<min(lum(bg),lum(p[3:7]).min())-22); out.append(min(n,6)); X=x+5; X=W-1-X if fl else X; where.append((y,X) if tr else (X,y))
    return np.array(out),np.array(dark),where
def flat(a,tol=5,box=None):
    """The commonest colour in the box (the sky) and where it is."""
    b=a if box is None else a[box[1]:box[3],box[0]:box[2]]; q=(b.astype(int)//4); k=q[...,0]*4096+q[...,1]*64+q[...,2]; u,c=np.unique(k,return_counts=True); v=u[c.argmax()]; m=k==v; col=np.median(b[m],axis=0); return col,np.abs(a-col).max(2)<=tol
def loose(a,isbg,box,by=12):
    """Single pixels at most 3 pixels from the background that are darker than all eight neighbours by `by`: the crumbs a wrongly lit outline leaves."""
    x0,y0,x1,y1=box; l=(a[y0:y1,x0:x1]@np.array([.299,.587,.114])); b=isbg[y0:y1,x0:x1]; n=np.full(l.shape,1e9); near=np.zeros(b.shape,bool)
    for j in range(-3,4):
        for i in range(-3,4):
            if max(abs(i),abs(j))==1: n=np.minimum(n,np.roll(l,(j,i),(0,1)))
            near|=np.roll(b,(j,i),(0,1))
    m=(l<n-by)&near; m[:4]=m[-4:]=False; m[:,:4]=m[:,-4:]=False; return m
