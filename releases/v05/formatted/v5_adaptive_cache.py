"""Independent prototype: variable-size compression and adaptive random-update cache.
All updates change actual bytes; dirty cache entries are encoded on eviction/flush.
This in-memory prototype is not integrated with the full-capacity O_DIRECT engine.
"""
import random, time, zlib, collections, json
B=16384; N=2048; OPS=16000; CAP=64

def encode(b):
    if b.count(b[:1])==len(b): return b'C'+bytes(b[:1])
    c=zlib.compress(b,1)
    return b'Z'+c if len(c)<len(b) else b'R'+bytes(b)
def decode(c):
    return bytearray(c[1:]*B if c[0]==67 else zlib.decompress(c[1:]) if c[0]==90 else c[1:])
def distributions():
    r=random.Random(19); a=bytearray(B)
    out=[]
    for label,b in [('constant',a),('sparse',bytearray(a)),('mixed',bytearray(a)),('random',bytearray(r.randbytes(B))),('constant_again',bytearray(a))]:
        if label=='sparse':
            for _ in range(100): b[r.randrange(B)]=r.randrange(1,256)
        if label=='mixed': b[:B//2]=r.randbytes(B//2)
        c=encode(b); assert decode(c)==b; out.append(dict(distribution=label,mode=chr(c[0]),bytes=len(c)))
    return out

def trace(hot):
    r=random.Random(43); return [(r.randrange(16) if hot and r.random()<.9 else r.randrange(N),r.randrange(B),r.randrange(8)) for _ in range(OPS)]
def bench(policy, ops, initial):
    backing=initial.copy(); cache=collections.OrderedDict(); seen=collections.OrderedDict(); hits=0; encodes=0; decodes=0; evictions=0
    start=time.perf_counter()
    for k,p,bit in ops:
        if k in cache:
            hits+=1; b=cache.pop(k); cache[k]=b; b[p]^=1<<bit; continue
        b=decode(backing[k]); decodes+=1; b[p]^=1<<bit
        # Two-touch admission with bounded ghost history; prevents one-off accesses evicting hot pages.
        admit=policy=='LRU' or (policy=='adaptive' and k in seen)
        if policy=='adaptive':
            seen.pop(k,None); seen[k]=None
            if len(seen)>CAP*4: seen.popitem(last=False)
        if admit:
            if len(cache)==CAP:
                old,data=cache.popitem(last=False); backing[old]=encode(data); encodes+=1; evictions+=1
            cache[k]=b
        else: backing[k]=encode(b); encodes+=1
    for k,b in cache.items(): backing[k]=encode(b); encodes+=1
    elapsed=time.perf_counter()-start
    expected=[decode(x) for x in initial]
    for k,p,bit in ops: expected[k][p]^=1<<bit
    errors=sum(decode(c)!=b for c,b in zip(backing,expected)); assert errors==0
    return dict(policy=policy,seconds=round(elapsed,6),updates_per_s=round(len(ops)/elapsed),hits=hits,encodes=encodes,decodes=decodes,evictions=evictions,encoded_bytes=sum(map(len,backing)),errors=errors)
if __name__=='__main__':
    r=random.Random(11); initial=[]
    for i in range(N):
        a=bytearray(B); a[:B//2]=r.randbytes(B//2); initial.append(encode(a))
    print(json.dumps({'distribution_test':distributions()}),flush=True)
    for hot in (True,False):
        ops=trace(hot)
        for p in ('direct','LRU','adaptive'):
            print(json.dumps({'workload':'90% hot' if hot else 'uniform random',**bench(p,ops,initial)}),flush=True)
