import sys,re,subprocess
import numpy as np
O,P=[a.replace('/','\\') for a in sys.argv[1:3]]; bad=0
def chk(ok,m):
    global bad; print(('ok   ' if ok else 'FAIL ')+m); bad|=not ok
def run(*a): return subprocess.run([P+'/tools/ffmpeg.exe','-hide_banner','-nostdin',*a],capture_output=True,creationflags=0x08000000)
def tracks(p):                                           # lengths as the file itself states them: samples of each track and how many are skipped at the start
    import struct
    d=open(p,'rb').read(); r={}
    def walk(o,e,q):
        while o+8<=e:
            n,t=struct.unpack('>I4s',d[o:o+8]); h=8; t=t.decode('latin1')
            if n==1: n=struct.unpack('>Q',d[o+8:o+16])[0]; h=16
            if n<h: break
            c=o+h
            if t=='trak': u={}; walk(c,o+n,u); r[u['type']]=u
            elif t in ('moov','mdia','edts'): walk(c,o+n,q)
            elif t=='mdhd': q['ts'],q['dur']=struct.unpack('>II',d[c+12:c+20]) if d[c]==0 else struct.unpack('>IQ',d[c+20:c+32])
            elif t=='hdlr' and 'type' not in q: q['type']=d[c+8:c+12].decode()
            elif t=='elst': q['start']=struct.unpack('>i',d[c+12:c+16])[0]
            o+=n
    walk(0,len(d),{}); return r
N=int(re.search(r'= frames=(\d+)',open(O+'/R08.log',encoding='utf8').read())[1]); D=N/59.8261
for f,fps in (('v60.mp4',60),('v30.mp4',30)):
    e=run('-i',O+'/'+f,'-map','0:v:0','-vf','showinfo','-vsync','0','-f','null','-').stderr.decode('utf8','replace')
    t=np.array([float(v) for v in re.findall(r'pts_time:\s*([\d.]+)',e)]); v=len(t)/fps
    a=np.frombuffer(run('-i',O+'/'+f,'-map','0:a:0','-f','s16le','-ac','2','-ar','48000','-').stdout,np.int16).reshape(-1,2); s=len(a)/48000
    chk(len(t)>1 and np.abs(np.diff(t)-1/fps).max()<2e-5*fps/30+1e-5,f'{f}: {len(t)} frames, every step {np.diff(t).min()*1000:.3f} to {np.diff(t).max()*1000:.3f} ms ({1000/fps:.3f} expected)')
    # AAC comes in blocks of 1024 samples; the file says how many samples of the last block count. Players stop there, this old ffmpeg decodes the block to its end, so the rest must be silence.
    k=tracks(O+'/'+f); q=k['soun']; z=(q['dur']-q['start'])/q['ts']; vz=(k['vide']['dur'])/k['vide']['ts']; rest=a[round(z*48000):]
    chk(abs(v-z)<0.0005 and abs(vz-v)<0.0005,f'{f}: video {v:.4f} s, sound track {z:.4f} s ({abs(v-z)*1000:.3f} ms apart)')
    chk(0<=s-z<1024/48000+1e-6 and (len(rest)==0 or np.abs(rest[-min(len(rest),256):].astype(int)).max()<=64),f'{f}: {len(rest)} padding samples behind the end, last ones at most {0 if len(rest)==0 else np.abs(rest[-256:].astype(int)).max()} of 32768')
    chk(abs(v-D)<=1/fps,f'{f}: clip lasts {D:.4f} s'); chk(np.abs(a.astype(float)).mean()>20,f'{f}: the sound is not silence (mean level {np.abs(a.astype(float)).mean():.0f})')
    k=np.abs(a.astype(float)).mean(1); globals()['s%d'%fps]=k
def lag(a,b):                                            # samples by which a is later than b
    n=len(a); c=np.fft.irfft(np.fft.rfft(a-a.mean(),2*n)*np.conj(np.fft.rfft(b-b.mean(),2*n))); q=int(c.argmax()); return q-2*n if q>n else q
n=min(len(s60),len(s30)); w=36000; q=[lag(s60[i:i+w],s30[i:i+w])/48 for i in (0,n-w-2048)]
chk(abs(q[0])<4 and abs(q[1])<1000/60,f'the same sounds come at the same time in both files: {q[0]:.2f} ms apart at the start, {q[1]:.2f} ms at the end (each file ends on a whole frame)')
sys.exit(bool(bad))
