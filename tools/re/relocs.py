import struct,sys
def relocs(fn):
    d=open(fn,'rb').read()
    h=struct.unpack_from('<14H',d)
    img=d[h[4]*16:(h[2]-1)*512+(h[1] or 512)]; eo=h[11]*16
    i=img.find(b'Packed file is corrupt',eo)+len(b'Packed file is corrupt')
    r=[]
    for seg in range(16):
        n=struct.unpack_from('<H',img,i)[0]; i+=2
        for k in range(n):
            o=struct.unpack_from('<H',img,i)[0]; i+=2; r.append(seg*0x10000+o)
    return r
if __name__=='__main__':
    for v in ('107','102'):
        r=relocs(f'sc{v}.exe'); print(v,len(r),r[:5])
        open(f'sc{v}.rel','w').write('\n'.join(map(str,r)))
