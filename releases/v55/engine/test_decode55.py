"""Differential V54/native replay tests with valid, torn and corrupted images."""
import random, struct, hashlib
import patch54 as ref
import patch55, patch55_decode as native
rng=random.Random(5503)
assert native.lib is not None
counts={'valid':0,'malformed':0,'backing_rejected':0}
def check(raw,cur,valid=None):
    out=[]
    for decoder in (ref.decode,native.decode):
        try:out.append(('ok',decoder(raw,lambda phase,o,n:cur[o:o+n])))
        except ValueError:out.append(('reject',None))
    assert out[0]==out[1],(out[0][0],out[1][0])
    if valid is not None:assert (out[0][0]=='ok')==valid
    return out[0][0]=='ok'
def seal(raw):return bytes(raw)+hashlib.sha256(raw).digest()
for i in range(400):
    n=rng.randrange(1,20000);b=rng.randbytes(n);a=bytearray(b)
    for j in range(rng.randrange(0, min(n,100)+1)):
        lo=rng.randrange(n);z=min(n-lo,rng.randrange(1,20));a[lo:lo+z]=rng.randbytes(z)
    a=bytes(a);j={'phase':'base','writes':[[0,b,a]],'cursor':0}
    raw=patch55.encode(j);assert raw==ref.encode(j)
    torn=bytes(x if rng.randrange(2) else y for x,y in zip(b,a))
    for cur in (b,a,torn):assert check(raw,cur,True);counts['valid']+=1
    # Outer hash intentionally recomputed to exercise parser rather than only checksum.
    for _ in range(4):
        bad=bytearray(raw[:-32]);k=rng.randrange(len(bad));bad[k]^=1<<rng.randrange(8)
        check(seal(bad),torn);counts['malformed']+=1
    # Truncation with correct outer checksum, including record header boundaries.
    bad=raw[:rng.randrange(len(raw)-32)];check(seal(bad),torn,False);counts['malformed']+=1
    # For sparse records, a third byte value cannot be accepted.
    _,m,_=ref.HDR.unpack_from(raw);o,nn,kind,k=ref.REC.unpack_from(raw,ref.HDR.size+m)
    if kind==1:
        bad=bytearray(b);bad[0]=next(x for x in range(256) if x not in (b[0],a[0]));check(raw,bytes(bad),False);counts['backing_rejected']+=1
# Force dense full fallback, multi-record and maximum image boundaries.
for n in (1,32,4096,4<<20):
    b=b'\x00'*n;a=b'\xff'*n;raw=patch55.encode({'phase':'arena','writes':[[0,b,a]]});assert check(raw,b,True);counts['valid']+=1
for k in (2,64):
    b=rng.randbytes(4096*k);writes=[]
    for i in range(k):
        x=b[i*4096:(i+1)*4096];y=bytearray(x);y[255]^=1;writes.append([i*4096,x,bytes(y)])
    raw=patch55.encode({'phase':'arena','writes':writes});assert check(raw,b,True);counts['valid']+=1
print('PASS',counts,'total',sum(counts.values()))
