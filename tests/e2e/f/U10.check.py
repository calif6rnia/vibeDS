import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]
def state(n):
    import glob; f=glob.glob(O+'/data/states/*/'+n+'.mln'); ok(len(f)==1,'state file '+n); return mram(f[0]) if f else sys.exit(1)
a,b=state('cheat on'),state('cheat off')
ok(word(a,0x023FF000)==0x11223344,f'32 bit code on: {word(a,0x023FF000):08X}'); ok(word(a,0x023FF004)&0xFFFF==0x5566,f'16 bit code on: {word(a,0x023FF004)&0xFFFF:04X}')
ok(word(b,0x023FF000)==0 and word(b,0x023FF004)==0,f'off: {word(b,0x023FF000):08X} {word(b,0x023FF004):08X}')
done()
