import struct,sys,re
b=open('sc107.bin','rb').read(); DS=0x37630
# scan listing for q[Dxxxx] (double) and d[Dxxxx] (float)
txt=sys.stdin.read()
seen=set()
for m in re.finditer(r'\b([qd])\[D([0-9a-f]{4})\]',txt):
    k=m.groups()
    if k in seen: continue
    seen.add(k); a=int(k[1],16)
    if DS+a+8>len(b): continue
    v=struct.unpack_from('<d' if k[0]=='q' else '<f',b,DS+a)[0]
    print('%s[D%s] = %r'%(k[0],k[1],v))
