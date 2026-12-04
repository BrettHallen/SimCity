# Emulates the SimCity v1.10 loader up to the C startup and dumps memory.
# Usage: python3 unpack110_emu.py 4 1000 path/to/SIMCITY.EXE  (run again with 2000; the words that differ by 0x1000 are relocations)
import struct,sys
from unicorn import *
from unicorn.x86_const import *
b=open(sys.argv[3],'rb').read()
img=b[0x200:]
PSP=int(sys.argv[2],16); LOAD=PSP+0x10
mu=Uc(UC_ARCH_X86,UC_MODE_16)
mu.mem_map(0,0x100000)
mu.mem_write(LOAD*16,img)
psp=bytearray(256); psp[0]=0xcd; psp[1]=0x20; struct.pack_into('<H',psp,2,0x9fff)
mu.mem_write(PSP*16,bytes(psp))
# start at original entry, skipping crack loader
mu.reg_write(UC_X86_REG_CS,LOAD+0xe0); mu.reg_write(UC_X86_REG_IP,0)
mu.reg_write(UC_X86_REG_DS,PSP); mu.reg_write(UC_X86_REG_ES,PSP)
mu.reg_write(UC_X86_REG_SS,LOAD+0xcc0+0x10); mu.reg_write(UC_X86_REG_SP,0xd212)
# place IRET stubs: IVT all point at F000:0000 + n
for n in range(256):
    mu.mem_write(n*4,struct.pack('<HH',n,0xf000))
mu.mem_write(0xf0000,b'\xcf'*256)
state={'last':None,'n':0}
def intr(uc,intno,ud):
    ah=uc.reg_read(UC_X86_REG_AH)
    pass # ah=%x'%(intno,ah),file=sys.stderr)
    if intno==0x21 and ah==0x4c: uc.emu_stop()
    if intno==0x21 and ah==0x30: uc.reg_write(UC_X86_REG_AX,0x0005)
    # emulate iret
    ss=uc.reg_read(UC_X86_REG_SS); sp=uc.reg_read(UC_X86_REG_SP)
mu.hook_add(UC_HOOK_INTR,intr)
cs0=LOAD+0xe0
def code(uc,addr,size,ud):
    cs=uc.reg_read(UC_X86_REG_CS)
    if state['last'] is not None and cs!=state['last']:
        print('CS change %x -> %x ip=%x'%(state['last'],cs,uc.reg_read(UC_X86_REG_IP)),file=sys.stderr)
        state['n']+=1
        if state['n']>=int(sys.argv[1]):
            uc.emu_stop()
    state['last']=cs
mu.hook_add(UC_HOOK_CODE,code)
try:
    mu.emu_start(cs0*16,0,count=200000000)
except UcError as e: print('err',e, hex(mu.reg_read(UC_X86_REG_CS)),hex(mu.reg_read(UC_X86_REG_IP)),file=sys.stderr)
regs={r:mu.reg_read(getattr(__import__("unicorn.x86_const").x86_const,'UC_X86_REG_'+r)) for r in 'CS IP DS ES SS SP'.split()}
print({k:hex(v) for k,v in regs.items()})
open("mem_%s.bin"%sys.argv[2],"wb").write(mu.mem_read(0,0xa0000))
