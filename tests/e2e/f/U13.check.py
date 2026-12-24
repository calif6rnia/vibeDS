# Reads the icon resource and the version text out of the built exe (own small PE reader) and compares every icon size with assets/brand/vibeds.ico, and that with the PNG logo.
import sys, os, struct, io, glob, pathlib
import numpy as np
from PIL import Image
out,pkg=sys.argv[1:3]; root=pathlib.Path(__file__).resolve().parents[4]; brand=root/'vibeDS/assets/brand'; bad=0
def ck(ok,t):
    global bad; bad|=not ok; print('PASS' if ok else 'FAIL',t)
exes=[os.environ['U13_EXE']] if os.environ.get('U13_EXE') else sorted(glob.glob(pkg+'/d_*.exe'),key=os.path.getmtime)[-1:] or [p for p in (pkg+'/vibeDS.exe',str(root/'build-app/bin/vibeDS.exe')) if os.path.isfile(p)][:1]
d=open(exes[0],'rb').read(); print('exe',exes[0],len(d),'bytes')
u=lambda f,o: struct.unpack_from('<'+f,d,o)
pe=u('I',60)[0]; n,opt=u('H',pe+6)[0],u('H',pe+20)[0]; ck(d[pe:pe+4]==b'PE\0\0' and u('H',pe+24)[0]==0x20b,'64-bit Windows program')
sec=[u('IIII',pe+24+opt+40*i+8) for i in range(n)]
off=lambda rva: next(p+rva-v for vs,v,rs,p in sec if v<=rva<v+max(vs,rs))
base=off(u('I',pe+24+112+16)[0]); res={}
def walk(o,path):
    a,b=u('HH',o+12)
    for i in range(a+b):
        k,v=u('II',o+16+8*i)
        if v>>31: walk(base+(v&0x7fffffff),path+[k])
        else: rva,size=u('II',base+v); res[tuple(path[:2])]=d[off(rva):off(rva)+size]
walk(base,[])
groups=[v for k,v in res.items() if k[0]==14]; ck(len(groups)==1,f'{len(groups)} icon group in the exe')
g=groups[0]; ents=[struct.unpack_from('<BBBBHHIH',g,6+14*i) for i in range(struct.unpack_from('<H',g,4)[0])]
ico=(brand/'vibeds.ico').read_bytes(); src={}
for i in range(struct.unpack_from('<H',ico,4)[0]):
    e=struct.unpack_from('<BBBBHHII',ico,6+16*i); src[e[0] or 256]=ico[e[7]:e[7]+e[6]]
got={(e[0] or 256):res[(3,e[7])] for e in ents}
ck(sorted(got)==sorted(src) and {16,32,48,256}<=set(got),f'sizes in the exe {sorted(got)}, in vibeds.ico {sorted(src)}')
ck(all(got[k]==src.get(k) for k in got),'every icon picture is byte for byte the one of assets/brand/vibeds.ico')
def pic(b,k):           # one picture as its own .ico, so that Pillow decodes PNG and bitmap entries alike
    return Image.open(io.BytesIO(struct.pack('<HHH',0,1,1)+struct.pack('<BBBBHHII',k%256,k%256,0,0,1,32,len(b),22)+b)).convert('RGBA')
A=lambda im: (lambda a: a[...,:3]*a[...,3:]/255)(np.asarray(im.convert('RGBA')).astype(float))
logo=Image.open(brand/'vibeds-256.png'); 
for k in sorted(got):
    if k>=40: e=np.abs(A(pic(got[k],k))-A(logo.resize((k,k),Image.LANCZOS))).mean(); ck(e<6,f'{k} px icon looks like vibeds-256.png, mean difference {e:.2f} of 255')
ver=b''.join(v for k,v in res.items() if k[0]==16).decode('utf-16le','ignore'); ck('vibeDS' in ver and 'GPLv3' in ver,'version text names vibeDS and GPLv3')
sheet=Image.new('RGB',(sum(got)+8*len(got),264),(120,130,130)); x=4
for k in sorted(got): im=pic(got[k],k); sheet.paste(im,(x,4),im); x+=k+8
sheet.save(out+'/icons_from_exe.png'); sys.exit(int(bad))
