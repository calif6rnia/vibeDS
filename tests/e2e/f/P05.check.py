import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]
def state(n):
    import glob; f=glob.glob(O+'/data/states/*/'+n+'.mln'); ok(len(f)==1,'state file '+n); return mram(f[0]) if f else sys.exit(1)
a,b=state('patched'),state('plain')
for adr,plain,patched in ((0x0221D074,0x00012000,0x00022000),(0x0221CE98,0x61382009,0x61382011),(0x0221D54C,0x43C12008,0x43C12010),(0x0221D090,0xFFFEB600,0xFFFE9600),(0x0225D1F0,0x0344F8DF,0x0384F8DF)):
    ok(word(a,adr)==patched and word(b,adr)==plain,f'{adr:08X}: with profile {word(a,adr):08X} (want {patched:08X}), without {word(b,adr):08X} (want {plain:08X})')
done()
