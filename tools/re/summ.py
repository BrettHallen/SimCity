import re,glob,collections,sys
V=sys.argv[1] if len(sys.argv)>1 else '107'
funcs={}; cur=None
for fn in sorted(glob.glob(f'lst{V}/seg_*.asm')):
    for l in open(fn):
        m=re.match(r'; ==== (\S+) ====',l)
        if m: cur=m.group(1); funcs[cur]={'n':0,'calls':[],'str':[],'g':set()}; continue
        if cur is None: continue
        f=funcs[cur]; f['n']+=1
        m=re.search(r'call\s+(?:far )?(f_\w+|[A-Za-z_]\w*)$',l.strip())
        if m and 'ptr' not in l: f['calls'].append(m.group(1))
        m=re.search(r"; '(.*)'",l)
        if m: f['str'].append(m.group(1)[:30])
        for g in re.findall(r'\b([FD][0-9a-f]{4})\b',l): f['g'].add(g)
callers=collections.Counter()
for k,f in funcs.items():
    for c in set(f['calls']): callers[c]+=1
if __name__=='__main__':
    for k,f in funcs.items():
        if k.startswith('f_0b79') : continue
        print('%-14s n=%4d callers=%2d calls=%s str=%s'%(k,f['n'],callers[k],','.join(sorted(set(f['calls'])))[:200],f['str'][:3]))
