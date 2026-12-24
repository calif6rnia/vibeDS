import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]
def state(n):
    import glob; f=glob.glob(O+'/data/states/*/'+n+'.mln'); ok(len(f)==1,'state file '+n); return mram(f[0]) if f else sys.exit(1)
import glob,struct
f=glob.glob(O+'/data/saves/*.sav'); d=open(f[0],'rb').read(); m,c,k=struct.unpack_from('<8sII',d,0x100)
ok(m==b'DUOSAVE\0' and k==c^0xA5A55A5A,'save intact'); ok(c==42,f'boot counter {c}: the imported save (41) was loaded and counted on')
a,b,i=(img(O,n+'.png') for n in ('boot','reset','imported')); ok(share(a,b)>0.02 and share(b,i)>0.02,f'screen shows another boot number after reset {share(a,b):.2f} % and import {share(b,i):.2f} %')
done()
