#!/usr/bin/env python3
"""Read-only ordered global bit queries across clean persisted shards.
Manifest: {"shards":[{"first":0,"groups":... ,"path":...},...]}
No seed, profile or generator inputs. No concurrent writer; not a transaction API.
"""
import json,sys,subprocess,bisect,struct
from pathlib import Path
G=4194304
def query(manifest,addresses,exe):
    shards=manifest['shards']; starts=[]; end=0; seen=set()
    if not shards: raise ValueError('empty manifest')
    for s in shards:
        if type(s['first']) is not int or type(s['groups']) is not int or s['first']!=end or s['groups']<=0: raise ValueError('range')
        path=Path(s['path']); st=path.stat(); identity=(st.st_dev,st.st_ino)
        if identity in seen: raise ValueError('duplicate backing file')
        seen.add(identity)
        with path.open('rb') as f: magic,bits,block,count=struct.unpack('<QQQQ',f.read(32))
        if magic not in (0x314b4c4237345653,0x314b4c4233355653) or bits!=s['groups']*G or block!=4096 or count!=bits//32768: raise ValueError('header/manifest mismatch')
        starts.append(end*G); end+=s['groups']
    batches=[[] for _ in shards]; out=[None]*len(addresses)
    for i,a in enumerate(addresses):
        if type(a) is not int or not 0<=a<end*G: raise ValueError('address')
        j=bisect.bisect_right(starts,a)-1;batches[j].append((i,a-starts[j]))
    for j,b in enumerate(batches):
        if not b: continue
        p=subprocess.run([str(exe),shards[j]['path']],input=''.join(f'{a}\n' for _,a in b),capture_output=True,text=True,timeout=25,check=True)
        lines=p.stdout.splitlines()
        if len(lines)!=len(b): raise ValueError('response length')
        for (i,a),line in zip(b,lines):
            actual,value=map(int,line.split());
            if actual!=a or value not in (0,1):raise ValueError('response')
            out[i]=value
    return out
if __name__=='__main__':
    m=json.loads(Path(sys.argv[1]).read_text());a=[int(s) for s in sys.stdin];print('\n'.join(map(str,query(m,a,sys.argv[2]))))
