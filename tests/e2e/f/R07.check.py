# Decoded by the libavcodec inside OpenCV (its own build, not the ffmpeg.exe that wrote the files; the Media Foundation reader is not in this OpenCV).
import sys,re
import cv2, numpy as np
O=sys.argv[1]; bad=0
def chk(ok,m):
    global bad; print(('ok   ' if ok else 'FAIL ')+m); bad|=not ok
N=int(re.search(r'= frames=(\d+)',open(O+'/R07.log',encoding='utf8').read())[1]); M=round(N/59.8261*30)
def read(f):
    c=cv2.VideoCapture(O+'/'+f,cv2.CAP_FFMPEG); chk(c.isOpened(),f'{f} opens in OpenCV'); r=[]
    while 1:
        k,i=c.read()
        if not k: break
        if not r: chk(i.shape==(720,1280,3),f'{f}: picture {i.shape[1]}x{i.shape[0]}')
        r.append(cv2.resize(i,(320,180),interpolation=cv2.INTER_AREA).astype(float)); 
        if len(r) in (3,31,51): cv2.imwrite(O+f'/{f[:-4]}_{len(r)-1}.png',i)
    chk(abs(len(r)-M)<=1,f'{f}: all {len(r)} frames decoded ({M} expected)'); return r
P,K,H=[read(f) for f in ('plain.mp4','keyed.mp4','held.mp4')]; n=min(map(len,(P,K,H))); D=lambda a,b:float(np.abs(a-b).mean())
pk=[D(P[i],K[i]) for i in range(n)]; hk=[D(H[i],K[i]) for i in range(n)]
print('     keyed against plain ',' '.join(f'{v:.1f}' for v in pk[::5])); print('     keyed against held  ',' '.join(f'{v:.1f}' for v in hk[::5]))
chk(max(pk[:5])<3,f'before the first key the picture is the plain one: difference {max(pk[:5]):.2f}'); chk(min(pk[50:])>15,f'from the second key on it is another view: at least {min(pk[50:]):.1f}')
m=int(np.argmin(hk)); chk(29<=m<=31 or hk[30]<=min(hk)+1,f'the exported frame that matches the held camera of frame 60 best is video frame {m} (30 expected), difference {hk[m]:.2f}'); chk(hk[m]<6 and hk[m]<.3*pk[30],f'and it matches: {hk[m]:.2f} against {pk[30]:.2f} for the plain camera')
st=[D(K[i],K[i+1]) for i in range(5,49)]; chk(max(st)<4*np.median(st)+3,f'movement without jumps: largest step {max(st):.1f}, median {np.median(st):.1f}')
sys.exit(bool(bad))
