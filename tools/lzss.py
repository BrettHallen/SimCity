"""LZSS decoder for SimCity DOS .PGF/.PPF/.PSN/.PSF files (4K ring buffer pre-filled with 0, r=4078, 3..18 byte matches).
Usage: python3 lzss.py outdir/ FILE...   writes FILE.bin into outdir"""
import sys
def unlzss(src, fill=0, N=4096, F=18, T=2):
    buf=bytearray([fill])*N; r=N-F; out=bytearray(); i=0; flags=0
    while i<len(src):
        flags>>=1
        if not flags&0x100:
            flags=src[i]|0xff00; i+=1
            if i>=len(src): break
        if flags&1:
            c=src[i]; i+=1; out.append(c); buf[r]=c; r=(r+1)&(N-1)
        else:
            if i+1>=len(src): break
            p=src[i]|((src[i+1]&0xf0)<<4); l=(src[i+1]&0xf)+T; i+=2
            for k in range(l+1):
                c=buf[(p+k)&(N-1)]; out.append(c); buf[r]=c; r=(r+1)&(N-1)
    return bytes(out)
if __name__=='__main__':
    import os; os.makedirs(sys.argv[1],exist_ok=True)
    for f in sys.argv[2:]:
        d=unlzss(open(f,'rb').read())
        o=os.path.join(sys.argv[1],os.path.basename(f)+'.bin'); open(o,'wb').write(d)
        print('%-14s %7d -> %7d'%(os.path.basename(f),os.path.getsize(f),len(d)))
