# The clip file holds the starting state, the save memory and one input per frame, and no video.
import sys,glob,struct,zlib,json,os
p=glob.glob(sys.argv[1]+'/data/**/*.duoclip',recursive=True); assert len(p)==1,p
d=open(p[0],'rb').read(); assert d[:8]==b'DUOCLIP\x1a'; o=12; c={}
while o<len(d):
    i=d[o:o+4].decode(); n,crc=struct.unpack('<QI',d[o+4:o+16]); b=d[o+16:o+16+n]; assert zlib.crc32(b)==crc,i; c[i]=b; o+=16+n
raw=lambda k: zlib.decompress(c[k][4:])
h=json.loads(c['HEAD']); s=raw('STAT'); b=raw('INPT'); o=0; runs=[]
def var():
    global o
    v=k=0
    while 1:
        x=b[o]; o+=1; v|=(x&127)<<k; k+=7
        if x<128: return v
while o<len(b):
    n=var(); k=var(); runs.append((n,k,*b[o:o+3])); o+=3
fr=sum(r[0] for r in runs); pressed=0
for r in runs: pressed|=~r[1]&0xFFF
pen={r[3:] for r in runs if r[2]&1}; nh=len(raw('HASH'))//8
print('chunks',{k:len(v) for k,v in c.items()},'file',len(d)); print('frames',h['frameCount'],'inputs',fr,'runs',len(runs),'buttons %03x'%pressed,'pen',sorted(pen),'hashes',nh,'state',len(s),'save',len(raw('SAVE')),'flags',h['flags'])
bad=[]
if set(c)!={'HEAD','CAMK','THMB','STAT','SAVE','INPT','HASH','END '}: bad.append('chunks')
if fr!=h['frameCount'] or fr<300: bad.append('one input per frame')
if pressed!=0xFFF: bad.append('a button was not recorded')
if len(pen)<3: bad.append('pen')
if len(s)<4<<20 or not raw('SAVE'): bad.append('state/save')
if nh!=fr//60: bad.append('hashes')
print('BAD '+', '.join(bad) if bad else 'file OK'); sys.exit(bool(bad))
