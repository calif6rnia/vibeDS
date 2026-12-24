# Shared helpers of the check.py files: picture comparison and reading the game's memory out of an exported state.
import sys,struct,os
import numpy as np
from PIL import Image
_bad=[0]
def ok(c,t):
    print(('ok   ' if c else 'FAIL ')+t); _bad[0]+=not c
def done(): sys.exit(1 if _bad[0] else 0)
def img(d,n): return np.asarray(Image.open(os.path.join(d,n)).convert('RGB')).astype(np.int16)
def share(a,b,t=8): return float((np.abs(a-b).max(axis=2)>t).mean()*100) # percent of pixels that differ by more than t
def mram(p,code=b'ADME'):
    d=open(p,'rb').read(); i=d.find(code)
    while i>=0:
        o=i-0x3FFE0C
        if o>0 and o+0x400000<=len(d) and all(32<=c<127 or c==0 for c in d[i-12:i]) and d[i-12]!=0: return d[o:o+0x400000]
        i=d.find(code,i+1)
    raise SystemExit('FAIL no main memory in '+p)
def word(m,a): return struct.unpack_from('<I',m,a&0x3FFFFF)[0]
