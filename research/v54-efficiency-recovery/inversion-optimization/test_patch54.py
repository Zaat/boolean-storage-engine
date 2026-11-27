import random, struct
from patch54 import encode,decode,HDR,REC,SPAN,MAX_SPANS,spans
from session54 import digest

def assert_reject(fn):
    try:fn()
    except ValueError:return
    raise AssertionError('accepted malformed patch')
def main():
    rng=random.Random(54);cases=0
    for n in (16,4096,1<<20):
        for kind in ('unchanged','sparse','dense'):
            b=rng.randbytes(n);a=bytearray(b)
            for i in (range(0,n,97) if kind=='sparse' else range(n) if kind=='dense' else ()):a[i]^=255
            a=bytes(a);j={'phase':'base','writes':[[32,b,a]]};r=encode(j)
            for current in (b,a,b[:n//2]+a[n//2:]):
                assert decode(r,lambda phase,o,z:current)==j;cases+=1
            assert_reject(lambda:decode(r[:-1]+bytes([r[-1]^1]),lambda *x:b))
    b=b'\0'*4096;a=b[:100]+b'\xff'*32+b[132:];j={'phase':'base','writes':[[32,b,a]]};r=encode(j)
    for i in (0,100,131,4095):
        bad=bytearray(b);bad[i]=1;assert_reject(lambda:decode(r,lambda *x:bytes(bad)))
    _,n,_=HDR.unpack_from(r);off=HDR.size+n;start=off+REC.size+64
    def corrupt(at,fmt,value):
        x=bytearray(r[:-32]);struct.pack_into(fmt,x,at,value);return bytes(x)+digest(x)
    for raw in (corrupt(start,'<I',4096),corrupt(start+4,'<I',0),corrupt(off+16,'<I',MAX_SPANS+1),corrupt(off+12,'<I',2)):
        assert_reject(lambda:decode(raw,lambda *x:b))
    assert spans(b'\0'*(MAX_SPANS*6+6), (b'\xff'+b'\0'*5)*(MAX_SPANS+1)) is None
    print(f'{cases} exact reconstruction cases (before/after/torn); 17 malformed/corrupt rejections; span-cap fallback PASS')
if __name__=='__main__':main()
