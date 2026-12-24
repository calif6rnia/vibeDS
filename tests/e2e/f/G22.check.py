# Compares every shot with the picture the core made (256x192 per screen), enlarged the way Standard mode does it.
import sys,re,json,subprocess,numpy as np
from PIL import Image
out,pkg=sys.argv[1:3]; log=open(out+'/G22_a.log',encoding='utf8').read(); bad=0
def rgb(p): return np.asarray(Image.open(p).convert('RGB')).astype(int)
core=rgb(re.search(r'= CORE (.*\.png)',log)[1].strip()); assert core.shape==(384,256,3),core.shape
top,bot=core[:192],core[192:]
def axis(n,src):                                    # nearest, with one output pixel of coverage at source pixel borders
    q=(np.arange(n)+0.5)*src/n-0.5; b=np.floor(q); f=np.clip((q-b-0.5)*max(n/src,1)+0.5,0,1); b=b.astype(int); return np.clip(b,0,src-1),np.clip(b+1,0,src-1),f
def enlarge(im,w,h):
    a,b,f=axis(h,192); f=f[:,None,None]; im=im[a]*(1-f)+im[b]*f; a,b,f=axis(w,256); f=f[None,:,None]; return im[:,a]*(1-f)+im[:,b]*f
for n,j in re.findall(r'= RECT (\w+) (\{"main".*\})\s*$',log,re.M):
    r=json.loads(j); shot=rgb(f'{out}/{n}.png'); H,W=shot.shape[:2]; own=np.full((H,W),-1)   # who covers which pixel
    items=[('main',r['main'],r['mainBottom'])]+([('second',r['second'],not r['mainBottom'])] if r['z'] else [])
    for i,(k,(x,y,w,h),_) in enumerate(items): own[int(y):int(y+h),int(x):int(x+w)]=i
    seen=np.ones((H,W),bool); seen[H-48:,:112]=False; seen[H-48:,W-112:]=False; own[~seen]=9     # the "Paused" badge of the interface
    outside=(own<0)&seen; ext=np.abs(shot[outside]-shot[2,2] if own[2,2]<0 else shot[outside]-shot[-2,-2]).max() if outside.any() else 0
    msg=[f'bars uneven by {ext}']; ok=ext==0
    for i,(k,(x,y,w,h),b) in enumerate(items):
        x,y,w,h=map(int,(x,y,w,h)); turn=r['rot']//90; pw,ph=(h,w) if turn%2 else (w,h); best=None; s=pw/256; whole=pw%256==0 and ph*4==pw*3
        for tw,th in {(pw,ph)}|({(pw+d,round((pw+d)*.75)) for d in(-1,0,1)}|{(round((ph+d)*4/3),ph+d) for d in(-1,0,1)} if not whole else set()):   # the texture is 4:3 to the pixel, the place may round differently
            e=np.rot90(enlarge(bot if b else top,tw,th),-turn)
            for dy in ([0] if whole else (-1,0,1)):
                for dx in ([0] if whole else (-1,0,1)):
                    m=12; eh,ew=e.shape[:2]; Y=slice(max(m,m-dy),min(h,eh)-m); X=slice(m,min(w,ew)-m); 
                    if k=='main' and len(items)==1 or whole: m=0; Y=slice(max(0,-dy),min(h,eh,H-y-dy)); X=slice(max(0,-dx),min(w,ew,W-x-dx))
                    if whole: A=shot[y:y+h,x:x+w]; B=e
                    else: A=shot[y+Y.start+dy:y+Y.stop+dy,x+X.start+dx:x+X.stop+dx]; B=e[Y,X]
                    M=(own[y:y+h,x:x+w]==i)[Y,X] if not whole else own[y:y+h,x:x+w]==i
                    if whole and k=='second' and r.get('rot') is not None:
                        R=11; M=M.copy(); M[:R,:R]=M[:R,-R:]=M[-R:,:R]=M[-R:,-R:]=False      # the PiP has rounded corners
                    d=np.abs(A-B).max(2)[M]; v=(d.max(),(d>2).mean())
                    if best is None or v[1]<best[1] or (v[1]==best[1] and v[0]<best[0]): best=v
        good=best[0]<0.01 if whole else best[0]<=3; ok&=good; msg.append(f"{k} {w}x{h} (x{s:.3f}) max diff {best[0]:.1f}, off {best[1]*100:.3f}%")
    ok&=abs(items[0][1][2]/items[0][1][3]-(.75 if r['rot']%180 else 4/3))<0.004
    print('ok  ' if ok else 'BAD ',n,'; '.join(msg)); bad|=not ok
ff=pkg+'/tools/ffmpeg.exe'; raw=subprocess.run([ff,'-v','error','-i',out+'/std.mp4','-frames:v','46','-f','rawvideo','-pix_fmt','rgb24','-'],capture_output=True).stdout
fr=np.frombuffer(raw,np.uint8).reshape(-1,768,1280,3).astype(int); live=rgb(out+'/replay_live.png')
def pic(f): return f[60:590,130:840]                # clear of the replay controls and the PiP
sc=[np.abs(pic(f)-pic(live)).mean() for f in fr]; k=int(np.argmin(sc)); f=fr[k]; bars=max(f[:,:126].max(),f[:,1154:].max())
g=f[:,128:1152].reshape(192,4,256,4,3); inner=g[:,1:3,:,1:3].mean((1,3)); steps=np.abs(g[:,1:3,:,1:3]-inner[:,None,:,None]).mean()
Image.fromarray(f.astype('uint8')).save(out+'/export_frame.png')
ok=sc[k]<4 and bars<=8 and steps<1.5 and f[:,128:140].max()>20 and f[:,1140:1152].max()>20
print('ok  ' if ok else 'BAD ',f'export frame {k}: mean diff to the live Standard view {sc[k]:.2f}, bars max {bars}, inside one DS pixel {steps:.2f}'); bad|=not ok
sys.exit(int(bad))
