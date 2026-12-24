import sys,os,glob,struct
o=sys.argv[1]; bad=0
def ck(n,ok):
    global bad; print(('PASS ' if ok else 'FAIL ')+n); bad|=not ok
sv=glob.glob(o+'/data/saves/**/*.sav',recursive=True)
print([(os.path.relpath(p,o),os.path.getsize(p)) for p in glob.glob(o+'/data/saves/**/*',recursive=True) if os.path.isfile(p)])
ck('exactly one save file',len(sv)==1)
if len(sv)==1:
    d=open(sv[0],'rb').read(); m,c,k=struct.unpack_from('<8sII',d,0x100)
    ck('8 KB, magic intact',len(d)==8192 and m==b'DUOSAVE\0')
    ck('counter %d is 4 (1 stop, 2 reset+quit, 1 quit paused), checksum ok'%c,c==4 and k==c^0xA5A55A5A)
    ck('no other byte changed',set(d[:0x100]+d[0x110:])=={0xFF})
    g=os.path.getmtime(o+'/live.png')-os.path.getmtime(sv[0]); ck('written %.2f s before the live shot, game still running'%g,g>0.5)
sys.exit(bad)
