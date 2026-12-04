# usage: nm.py f 007b_41ae Rand  |  nm.py g D6402 Map
import json,sys,os
k=sys.argv[1]; fn='names107.json' if k=='f' else 'gnames107.json'
d=json.load(open(fn)) if os.path.exists(fn) else {}
args=sys.argv[2:]
for i in range(0,len(args),2):
    a,n=args[i],args[i+1]
    if k=='f': a=a.replace('_',':')
    d[a]=n
json.dump(d,open(fn,'w'),indent=0,sort_keys=True)
