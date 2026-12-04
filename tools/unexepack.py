"""Unpack a Microsoft EXEPACK DOS executable to its raw load image (no relocation fix-ups: for analysis/disassembly only).
Usage: python3 unexepack.py SIMCITY.EXE SIMCITY.unpacked"""
import struct,sys
d=open(sys.argv[1],'rb').read()
(sig,last,pages,nrel,hdr,mn,mx,ss,sp,ck,ip,cs,rel,ov)=struct.unpack_from('<14H',d)
img=d[hdr*16:(pages-1)*512+(last or 512)]
eo=cs*16
rip,rcs,_,esize,rsp,rss,dlen=struct.unpack_from('<7H',img,eo)
assert img[eo+16:eo+18]==b'RB'
src=bytearray(img[:eo]); out=bytearray(dlen*16); out[:len(src)]=src
s=len(src); dst=dlen*16
while src[s-1]==0xff: s-=1
while True:
    op=src[s-1]; cnt=src[s-3]|src[s-2]<<8; s-=3
    if op&0xfe==0xb0:
        b=src[s-1]; s-=1; out[dst-cnt:dst]=bytes([b])*cnt; dst-=cnt
    elif op&0xfe==0xb2:
        out[dst-cnt:dst]=src[s-cnt:s]; s-=cnt; dst-=cnt
    else: raise SystemExit('bad op %x'%op)
    if op&1: break
print('unpacked %d bytes, real CS:IP=%04x:%04x SS:SP=%04x:%04x'%(len(out),rcs,rip,rss,rsp))
open(sys.argv[2],'wb').write(out)
