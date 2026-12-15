"""Differential native/Python validation; deterministic independent oracle inputs."""
import random, struct
import native_replay54 as n
native=n.lib
assert native is not None
rng=random.Random(54)
def both(fn,*args):
    n.lib=native;a=fn(*args);n.lib=None;b=fn(*args);n.lib=native;assert a==b;return a
count=0
for width,maxmode in ((8,5),(8,6),(8,7),(16,4)):
    for _ in range(512):
        start=rng.randrange(0,1<<28)*8;at=start;entries=[]
        for i in range(rng.randrange(1,33)):
            cap=rng.randrange(1,515)*8;length=rng.randrange(1,cap+1);mode=rng.randrange(maxmode+1)
            entries.append(struct.pack('<II',at,length|(cap//8<<13)|(mode<<23)) if width==8 else struct.pack('<QII',at,length|(mode<<24),cap));at+=cap
        b=b''.join(entries);assert both(n.span,b,width,start,at-start,maxmode);count+=1
        assert not both(n.span,b,width,start+1,at-start,maxmode);count+=1
        bad=bytearray(b);i=rng.randrange(len(b));bad[i]^=1<<rng.randrange(8);both(n.span,bytes(bad),width,start,at-start,maxmode);count+=1
        assert not both(n.span,b[:-1],width,start,at-start,maxmode);count+=1
for _ in range(512):
    b=rng.randbytes(rng.randrange(1,8193));a=bytes(x^255 for x in b);mix=bytes(rng.choice((x,y)) for x,y in zip(b,a));assert both(n.samebytes,mix,b,a);count+=1
    bad=bytearray(mix);i=rng.randrange(len(b));bad[i]=b[i]^1;assert not both(n.samebytes,bytes(bad),b,a);count+=1
print(count,'native/Python differential tests PASS')

q=struct.pack("<II",32,8|(1<<13)|(6<<23));assert both(n.span,q,8,32,8,6) and not both(n.span,q,8,32,8,5)
print("Q4 mode accepted only by Q4 geometry PASS")

q=struct.pack("<II",32,8|(1<<13)|(7<<23));assert both(n.span,q,8,32,8,7) and not both(n.span,q,8,32,8,6)
print("Q32 mode accepted only by Q32 geometry PASS")
