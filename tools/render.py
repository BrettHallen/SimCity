"""Render an unpacked SimCity screen (.PPF.bin) to PNG for inspection (needs Pillow). Default EGA palette, so colours are approximate.
Usage: python3 render.py FILE.bin {line4|packed4|mono} WIDTH HEIGHT out.png
  line4   CEGA 640x350 / SEGA 320x200 (4 planes interleaved per scanline)
  packed4 TDY 320x200 (4 bpp, high nibble first)
  mono    CGA / MONO (1 bpp linear)"""
from PIL import Image
EGA=[(0,0,0),(0,0,170),(0,170,0),(0,170,170),(170,0,0),(170,0,170),(170,85,0),(170,170,170),(85,85,85),(85,85,255),(85,255,85),(85,255,255),(255,85,85),(255,85,255),(255,255,85),(255,255,255)]
import sys
from PIL import Image
EGA=[(0,0,0),(0,0,170),(0,170,0),(0,170,170),(170,0,0),(170,0,170),(170,85,0),(170,170,170),(85,85,85),(85,85,255),(85,255,85),(85,255,255),(255,85,85),(255,85,255),(255,255,85),(255,255,255)]
def planar(d,w,h,planes):
    im=Image.new('RGB',(w,h)); px=im.load(); ps=len(d)//planes; bpr=w//8
    for y in range(h):
        for x in range(w):
            v=0
            for p in range(planes):
                b=d[p*ps+y*bpr+x//8]
                v|=((b>>(7-x%8))&1)<<p
            px[x,y]=EGA[v] if planes==4 else ((255,)*3 if v else (0,)*3)
    return im
def packed4(d,w,h):
    im=Image.new('RGB',(w,h)); px=im.load()
    for y in range(h):
        for x in range(w):
            b=d[(y*w+x)//2]; v=(b>>4) if x%2==0 else b&15; px[x,y]=EGA[v]
    return im
def lineplanar(d,w,h,planes):
    im=Image.new('RGB',(w,h)); px=im.load(); bpr=w//8
    for y in range(h):
        for x in range(w):
            v=0
            for p in range(planes):
                b=d[(y*planes+p)*bpr+x//8]; v|=((b>>(7-x%8))&1)<<p
            px[x,y]=EGA[v]
    return im
f,mode,w,h,out=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4]),sys.argv[5]
d=open(f,'rb').read()
im={'planar4':lambda:planar(d,w,h,4),'packed4':lambda:packed4(d,w,h),'line4':lambda:lineplanar(d,w,h,4),'mono':lambda:planar(d,w,h,1)}[mode]()
im.save(out)
