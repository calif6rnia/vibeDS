# Measures the exported files themselves (decoded with the package's ffmpeg): size, frame count, rate, sound length, 4:3 picture, UI on/off, cancel leaves nothing.
import sys,os,re,glob,subprocess
import numpy as np
from PIL import Image
O,P=sys.argv[1:3]; FF=P+'/tools/ffmpeg.exe'; bad=0
def chk(ok,t):
    global bad; print(('ok   ' if ok else 'FAIL ')+t); bad|=not ok
def run(a): return subprocess.run([FF,'-hide_banner','-nostdin']+a,capture_output=True,creationflags=0x08000000)
def secs(m): return int(m[0])*3600+int(m[1])*60+float(m[2])
N=int(re.search(r'frames=.*?= frames=(\d+)',open(O+'/R09_a.log',encoding='utf8').read()).group(1))
dur=N/59.8261
def info(f,w,h,fps):
    if not os.path.isfile(O+'/'+f): chk(False,f+' missing'); return
    e=run(['-i',O+'/'+f,'-map','0:v:0','-f','null','-']).stderr.decode('utf8','replace')
    m=re.search(r'Video: h264.*?(\d{3,5})x(\d{3,5}).*?([\d.]+) fps',e); n=int(re.findall(r'frame=\s*(\d+)',e)[-1])
    a=run(['-i',O+'/'+f,'-map','0:a:0','-f','null','-']).stderr.decode('utf8','replace'); al=secs(re.findall(r'time=(\d+):(\d+):([\d.]+)',a)[-1])
    chk((int(m[1]),int(m[2]))==(w,h) and float(m[3])==fps and abs(n-dur*fps)<=1.5 and abs(al-n/fps)<0.05,f'{f}: {m[1]}x{m[2]} {m[3]} fps, {n} frames (clip {dur:.2f} s), sound {al:.2f} s')
def frame(f,t):
    q=O+'/'+f[:-4]+'.png'; run(['-y','-i',O+'/'+f,'-vf',f"select='gte(t,{t})'",'-frames:v','1',q]); return np.asarray(Image.open(q).convert('RGB')).astype(float)
def bars(a):
    c=np.where(a.max(axis=(0,2))>24)[0]; r=np.where(a.max(axis=(1,2))>24)[0]; return c[0],a.shape[1]-1-c[-1],r[0],a.shape[0]-1-r[-1]
info('a1080.mp4',1920,1080,60); info('b720.mp4',1280,720,30); info('c1080_noui.mp4',1920,1080,60); info('d1440.mp4',2560,1440,30); info('e2160.mp4',3840,2160,60)
T=dur*.5; a,b,c,d,e=[frame(f,T) for f in ('a1080.mp4','b720.mp4','c1080_noui.mp4','d1440.mp4','e2160.mp4')]
B=bars(a); chk(max(B)<=4,f'remastered fills 16:9, black borders l/r/t/b {B}')
def main_rect(a):                                     # borders of the main picture, measured in the left half (the second screen is off in these files)
    m=a.max(axis=2); return int(np.argmax((m>24).mean(axis=0)>.5))
B=main_rect(b); chk(abs(B-160)<=3,f'standard is 4:3: picture starts at x={B} (160 expected)')
def sharp(a): g=a.mean(axis=2); return float(np.abs(g[:-1,1:-1]*2-g[:-1,:-2]-g[:-1,2:]).mean())
def small(a): return np.asarray(Image.fromarray(a.astype('uint8')).resize((640,360),Image.BOX)).astype(float)
x=np.abs(small(a)-small(b)).mean(); chk(x>4,f'standard differs from remastered: mean {x:.1f}')
ui=np.abs(small(a)-small(c)).max(axis=2); chk((ui>30).mean()>.01,f'game UI off changes {(ui>30).mean()*100:.1f} % of the picture'); chk((ui<12).mean()>.5,f'and leaves {(ui<12).mean()*100:.1f} % of it alone')
for n,q in (('2160p',e),): x=np.abs(small(a)-small(q)).mean(); chk(x<8,f'{n} shows the same picture as 1080p: mean difference {x:.2f}')
X=np.abs(small(a)-small(d)).max(axis=2); q=X[14:115,15:155]; out=X.copy(); out[:125,:170]=0   # the second screen sits at the top left by default
chk((q>25).mean()>.5 and (out>40).mean()<.01,f'1440p with the second screen on: {(q>25).mean()*100:.0f} % of its place changed, {(out>40).mean()*100:.2f} % elsewhere')
up=np.asarray(Image.fromarray(a.astype('uint8')).resize((3840,2160),Image.BICUBIC)).astype(float); chk(sharp(e)>1.15*sharp(up),f'2160p has real extra detail: {sharp(e):.2f} against {sharp(up):.2f} for enlarged 1080p')
left=[f for f in os.listdir(O) if f.startswith('.duolume-export') or f.startswith('cancelled')]; chk(not left,f'cancelled export left no file {left}')
sys.exit(bad)
