# show.py NAME_or_seg_off  -> compact listing of function
import sys,re,glob,json
q=sys.argv[1]
names=json.load(open('names107.json'))
inv={v:k for k,v in names.items()}
if q in inv: s,o=inv[q].split(':')
else: s,o=q.split('_')[-2:] if q.startswith('f_') else q.split('_')
lines=open('lst107/seg_%s.asm'%s).read().split('\n')
nm=names.get('%s:%s'%(s,o),'f_%s_%s'%(s,o))
out=[];p=False
for l in lines:
    if l.startswith('; ==== '):
        if p: break
        if l.strip()=='; ==== %s ===='%nm: p=True
    if not p: continue
    if re.search(r"mov\s+es, SEG_",l) or re.search(r": (wait|nop)\s*$",l): continue
    l=re.sub(r'^  ([0-9a-f]{4}): ',r'\1 ',l)
    l=re.sub(r'word ptr ','',l); l=re.sub(r'\s+',' ',l)
    out.append(l)
# drop standard epilogue lines
txt='\n'.join(out)
txt=re.sub(r'\n[0-9a-f]{4} pop (si|di)\n[0-9a-f]{4} pop (si|di)\n[0-9a-f]{4} mov sp, bp\n[0-9a-f]{4} pop bp\n([0-9a-f]{4}) (ret|retf)',r'\n\3 RET',txt)
txt=re.sub(r'\n[0-9a-f]{4} pop (si|di)\n[0-9a-f]{4} mov sp, bp\n[0-9a-f]{4} pop bp\n([0-9a-f]{4}) (ret|retf)',r'\n\2 RET',txt)
txt=re.sub(r'\n[0-9a-f]{4} mov sp, bp\n[0-9a-f]{4} pop bp\n([0-9a-f]{4}) (ret|retf)',r'\n\1 RET',txt)
txt=re.sub(r'\n[0-9a-f]{4} push cs\n([0-9a-f]{4}) call ',r'\n\1 call ',txt)
txt=re.sub(r'\n([0-9a-f]{4}) add sp, (\d+|0x[0-9a-f]+)(?=\n)','',txt)
print(txt)
