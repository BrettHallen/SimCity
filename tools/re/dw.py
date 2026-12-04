import struct,sys
b=open('sc%s.bin'%(sys.argv[3] if len(sys.argv)>3 else '107'),'rb').read()
DS=0x37630 if (len(sys.argv)<=3 or sys.argv[3]=='107') else int(open('ds102').read(),16)*16
a=int(sys.argv[1],16); n=int(sys.argv[2])
print(' '.join('%d'%struct.unpack_from('<h',b,DS+a+2*i)[0] for i in range(n)))
