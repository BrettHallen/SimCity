import re,glob,difflib,sys,collections
def load(V):
    F=collections.OrderedDict();cur=None
    for fn in sorted(glob.glob(f'lst{V}/seg_*.asm')):
        seg=fn[-8:-4]
        for l in open(fn):
            m=re.match(r'; ==== (\S+) ====',l)
            if m: cur=(seg,m.group(1));F[cur]=[];continue
            m=re.match(r'\s+([0-9a-f]{4}): (\S+)\s*(.*)',l)
            if m and cur:
                mn,op=m.group(2),m.group(3).split(';')[0].strip()
                if mn=='mov' and op.startswith('es, SEG'): continue
                F[cur].append((m.group(1),mn,op))
    return F
def norm(i):
    a,mn,op=i
    op=re.sub(r'\[[^\]]*\]','[M]',op)
    if mn.startswith('j') or mn in('call','lcall'): op='T'
    op=re.sub(r'SEG_\w+','S',op)
    return mn+' '+op
A=load('107');B=load('102')
NB={k:[norm(i) for i in v] for k,v in B.items()}
want=sys.argv[1:]
out=[]
for k,v in A.items():
    if want and k[1] not in want and k[0] not in want: continue
    na=[norm(i) for i in v]
    if len(na)<4: continue
    best=None;br=0
    for kb,nb in NB.items():
        if abs(len(nb)-len(na))>max(20,len(na)*0.3): continue
        sm=difflib.SequenceMatcher(None,na,nb,autojunk=False)
        if sm.real_quick_ratio()<br or sm.quick_ratio()<br: continue
        r=sm.ratio()
        if r>br: br=r;best=kb
    if not best: print('NOMATCH',k);continue
    vb=B[best];nb=NB[best]
    sm=difflib.SequenceMatcher(None,na,nb,autojunk=False)
    diffs=[op for op in sm.get_opcodes() if op[0]!='equal']
    # also immediate diffs in equal blocks: compare raw ops for non-memory immediates
    imm=[]
    for t,i1,i2,j1,j2 in sm.get_opcodes():
        if t=='equal':
            for x,y in zip(v[i1:i2],vb[j1:j2]):
                ox=re.sub(r'\[[^\]]*\]','[M]',x[2]);oy=re.sub(r'\[[^\]]*\]','[M]',y[2])
                if x[1].startswith('j') or x[1] in ('call','lcall'): continue
                if ox!=oy and 'SEG_' not in ox: imm.append((x,y))
    if br<0.999 or imm:
        print(f'== {k[0]}:{k[1]} ~ {best[0]}:{best[1]} ratio {br:.3f}')
        for t,i1,i2,j1,j2 in diffs:
            print('  ',t,' | '.join(f'{a} {m} {o}' for a,m,o in v[i1:i2])[:300],' ==> ',' | '.join(f'{a} {m} {o}' for a,m,o in vb[j1:j2])[:300])
        for x,y in imm: print('   imm',x,'=>',y)
