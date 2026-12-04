import struct,collections,sys,re,json,os
from capstone import *
V=sys.argv[1] if len(sys.argv)>1 else '107'
b=bytearray(open(f'sc{V}.bin','rb').read())
_DE=json.load(open(f'cfg{V}.json'))['datastart']
for _i in range(_DE-1):
    if b[_i]==0xcd and 0x34<=b[_i+1]<=0x3d:
        n=b[_i+1]
        if n<=0x3b: b[_i]=0x9b; b[_i+1]=0xd8+(n-0x34)
        elif n==0x3c: b[_i]=0x9b; b[_i+1]=0x26
        else: b[_i]=0x9b; b[_i+1]=0x90
b=bytes(b)
R=[int(x) for x in open(f'sc{V}.rel').read().split()]
RS=set(R)
cfg=json.load(open(f'cfg{V}.json'))
DSEG=cfg['ds']; FSEG=cfg['fseg']; MSEG=cfg['mseg']; TAB=cfg['segtab']
segvals=sorted(set(struct.unpack_from('<H',b,a)[0] for a in R))
far=collections.defaultdict(set)
for a in R:
    if b[a-3]==0x9a:
        far[struct.unpack_from('<H',b,a)[0]].add(struct.unpack_from('<H',b,a-2)[0])
allsegs=sorted(set(segvals))
for x in cfg['dataseg']: far.pop(x,None)
codesegs=set(far)
for a in R:
    sv=struct.unpack_from('<H',b,a)[0]
    if sv in codesegs and b[a-3]!=0x9a and (a-2) not in RS and a>=cfg['datastart']:
        far[sv].add(struct.unpack_from('<H',b,a-2)[0])
def segend(s):
    for t in allsegs:
        if t>s: return t*16
    return len(b)
for s0 in list(far):
    base=s0*16; e=segend(s0)
    for m in re.finditer(rb'\x55\x8b\xec',b[base:e]):
        p=base+m.start()
        if b[p-1] in (0xc3,0xcb,0x90,0) or b[p-3] in (0xca,0xc2): far[s0].add(m.start())
names={}
if os.path.exists(f'names{V}.json'): names=json.load(open(f'names{V}.json'))
gn={}
if os.path.exists(f'gnames{V}.json'): gn=json.load(open(f'gnames{V}.json'))
md=Cs(CS_ARCH_X86,CS_MODE_16)
def fname(s,o):
    k='%04x:%04x'%(s,o); return names.get(k,'f_'+k.replace(':','_'))
STR={}
for m in re.finditer(rb'[\x20-\x7e\n]{3,}\x00',b[DSEG*16:]):
    STR[m.start()]=m.group()[:-1].decode()[:40]
def gname(pfx,off): k=pfx+'%04x'%off; return gn.get(k,k)
OFF=r'(0x[0-9a-f]+|\d+)'
def annot(op,curES):
    # returns new op
    def rep(m):
        seg=m.group(1); inner=m.group(2)
        mm=re.match(r'^((?:bx|si|di|bp)(?: \+ (?:si|di))?)?(?:\s*([+-])\s*)?'+OFF+'?$',inner)
        if not mm or not mm.group(3): return m.group(0)
        regs=mm.group(1); sign=mm.group(2); off=int(mm.group(3),0)
        if regs and 'bp' in regs: return m.group(0)
        if seg=='ss:' or seg=='cs:': return m.group(0)
        if sign=='-': off=(-off)&0xffff
        if seg=='es:':
            if curES is None: return m.group(0)
            pfx='F' if curES==FSEG else ('D' if curES==DSEG else 'S%04x_'%curES)
        else: pfx='D'
        nm=gname(pfx,off)
        return (seg or '')+'['+(regs+' + ' if regs else '')+nm+']'
    return re.sub(r'(es:|ss:|cs:)?\[([^\]]+)\]',rep,op)
os.makedirs(f'lst{V}',exist_ok=True)
for s in sorted(far):
    base=s*16; end=segend(s); code=b[base:end]
    todo=sorted(far[s]); funcs=set(far[s]); insns={}; labels=set()
    while todo:
        pc=todo.pop()
        while pc<len(code):
            if pc in insns: break
            ins=next(md.disasm(code[pc:pc+16],pc),None)
            if ins is None: break
            insns[pc]=ins
            m=ins.mnemonic
            if m=='call' and ins.op_str.startswith('0x'):
                t=int(ins.op_str,16); funcs.add(t); todo.append(t)
            if m.startswith('j') or m.startswith('loop'):
                if ins.op_str.startswith('0x'):
                    t=int(ins.op_str,16); labels.add(t); todo.append(t)
                if m=='jmp':
                    mm=re.match(r'word ptr cs:\[bx \+ (0x[0-9a-f]+)\]',ins.op_str)
                    if mm:
                        tb=int(mm.group(1),16); n=None
                        for back in range(1,12):
                            pi=insns.get(pc-back)
                            if pi is not None and pi.mnemonic=='cmp' and re.match(r'(ax|bx), (0x[0-9a-f]+|\d+)$',pi.op_str):
                                n=int(pi.op_str.split(', ')[1],0)+1; break
                        if n and n<64:
                            for k in range(n):
                                t=struct.unpack_from('<H',code,tb+2*k)[0]; labels.add(t); todo.append(t)
                    break
            if m in ('ret','retf','iret'): break
            pc+=ins.size
    lines=[]; curES=None
    for pc in sorted(insns):
        ins=insns[pc]
        if pc in labels or pc in funcs: curES=None
        if pc in funcs: lines.append('\n; ==== %s ===='%fname(s,pc))
        if pc in labels: lines.append('L_%04x:'%pc)
        op=ins.op_str; cm=''; a=base+pc; mn=ins.mnemonic
        if mn in ('call','lcall') and ins.size==5 and (a+3) in RS:
            op='far '+fname(struct.unpack_from('<H',b,a+3)[0],struct.unpack_from('<H',b,a+1)[0])
        elif mn=='call' and op.startswith('0x'):
            op=fname(s,int(op,16))
        else:
            mm=re.match(r'es, word ptr \[(0x[0-9a-f]+)\]$',op)
            if mn=='mov' and mm and TAB[0]<=int(mm.group(1),16)<TAB[1]:
                curES=struct.unpack_from('<H',b,DSEG*16+int(mm.group(1),16))[0]; op='es, SEG_%04x'%curES
            else:
                op=annot(op,curES)
                if (mn in('les','pop') and op.startswith('es')) or (mn=='mov' and op.startswith('es,')) or mn=='lcall' or mn=='call': curES=None
            mm=re.search(r', (0x[0-9a-f]+)$',op)
            if mm and mn=='mov' and '[' not in op:
                v=int(mm.group(1),16)
                if v in STR: cm+=' ; %r'%STR[v]
            for k in range(ins.size-1):
                if a+k in RS: cm+=' ;seg=%04x'%struct.unpack_from('<H',b,a+k)[0]
        lines.append('  %04x: %-8s %s%s'%(pc,mn,op,cm))
    open(f'lst{V}/seg_%04x.asm'%s,'w').write('\n'.join(lines))
    print('%04x size %5x funcs %3d insns %5d'%(s,end-base,len(funcs),len(insns)))
