"""Independent process-death and real-store tests; no full-scale claim."""
import hashlib, os, pathlib, random, subprocess, sys, tempfile, time
from session54 import Session, CAP, MAX_REDO, encode_pool, decode_pool, digest, REDO, REDO_MAGIC
ENGINE=os.environ.get('ENGINE','/tmp/staged54');WORKER=os.environ.get('WORKER','/tmp/session54')
POINTS=['redo-write','redo-sync','redo-rename','redo-dirsync','pool-write','pool-sync','pool-rename','pool-dirsync','unlink','unlink-sync']
RECOVERY=['pool-write','pool-sync','pool-rename','pool-dirsync','unlink','unlink-sync']
ADDR=[0,63,64,32767,32768,4194303,4194304,8388607,64,65,65]
def create(base,mode=4,profile=3):
    subprocess.run([ENGINE,'init','0','2','2',str(profile),'0',str(mode),str(base)],check=True,stdout=subprocess.DEVNULL)
def hashfile(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def die(base,point,op='tx'):
    p=subprocess.run([sys.executable,__file__,'child',str(base),point,op],stdout=subprocess.DEVNULL)
    assert p.returncode==91,(point,p.returncode)
def expected(s,addresses):
    return {b:s.read(b)^(addresses.count(b)%2) for b in set(addresses)}
def verify(s,want):assert {b:s.read(b) for b in want}==want

def faults(parent):
    with tempfile.TemporaryDirectory(dir=parent) as d:
        base=pathlib.Path(d)/'base';create(base);side=pathlib.Path(str(base)+'.pool');redo=pathlib.Path(str(base)+'.redo');initial=side.read_bytes();bh=hashfile(base)
        with Session(base,WORKER) as s:
            prior={b:s.read(b) for b in set(ADDR)};want=expected(s,ADDR)
        for p in POINTS:
            side.write_bytes(initial);die(base,p)
            with Session(base,WORKER) as s:verify(s,prior if p in POINTS[:2] else want)
            with Session(base,WORKER) as s:verify(s,prior if p in POINTS[:2] else want)
            assert not redo.exists() and hashfile(base)==bh
        for p in RECOVERY:
            side.write_bytes(initial);die(base,'redo-rename');die(base,p,'recover')
            with Session(base,WORKER) as s:verify(s,want)
            with Session(base,WORKER) as s:verify(s,want)
            assert not redo.exists() and hashfile(base)==bh
        # Correctly checksummed but wrong identity, stale before/after, malformed payload; no publication.
        for kind in ['digest','length','identity','stale','pool']:
            side.write_bytes(initial);die(base,'redo-rename');r=bytearray(redo.read_bytes())
            if kind=='digest':r[-1]^=1
            elif kind=='length':r.pop()
            else:
                fields=list(REDO.unpack_from(r));payload=bytes(r[REDO.size:-32])
                if kind=='identity':fields[2]^=1
                elif kind=='stale':fields[-2]=b'x'*32
                else:payload=b'x'*32;fields[-1]=digest(payload)
                head=REDO.pack(*fields)+payload;r=bytearray(head+digest(head))
            redo.write_bytes(r)
            try:Session(base,WORKER);raise AssertionError(kind)
            except ValueError:pass
            assert side.read_bytes()==initial and hashfile(base)==bh;redo.unlink()
        print(f'{parent}: {len(POINTS)} transaction + {len(RECOVERY)} recovery interruptions, 5 malformed/stale rejection cases PASS',flush=True)

def profiles():
    for mode in (4,5):
        for profile in range(6):
            with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
                base=pathlib.Path(d)/'base';create(base,mode,profile);bh=hashfile(base)
                rng=random.Random(42);a=ADDR+[rng.randrange(8388608) for _ in range(1000)];controls=[rng.randrange(8388608) for _ in range(100)]
                with Session(base,WORKER) as s:
                    want=expected(s,a);want.update({b:s.read(b) for b in controls if b not in want})
                    s.flip(a);verify(s,want)
                    try:Session(base,WORKER);raise AssertionError('lock')
                    except BlockingIOError:pass
                    for invalid in [[],[-1],[8388608],[True],[0]*4097]:
                        try:s.flip(invalid);raise AssertionError('invalid')
                        except ValueError:pass
                with Session(base,WORKER) as s:verify(s,want);s.flip(a)
                # Native full verification against frozen generator after double flip; pool remains authoritative.
                env=dict(os.environ,V52_UNMUTATED='1')
                subprocess.run([ENGINE,'scan0','0','2','2',str(profile),'0',str(mode),str(base)],check=True,env=env,stdout=subprocess.DEVNULL)
                assert hashfile(base)==bh
                print(f'mode={mode} profile={profile} {len(a)} flips twice, reopen, lock, 5 invalid batches, native full scan PASS',flush=True)

def capacity():
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        base=pathlib.Path(d)/'base';create(base);side=pathlib.Path(str(base)+'.pool');bh=hashfile(base)
        with Session(base,WORKER) as s:
            for start in range(0,CAP,4096):s.flip([i*64 for i in range(start,min(CAP,start+4096))])
            raw=side.read_bytes();assert len(s.pool)==CAP
            try:s.flip([CAP*64]);raise AssertionError('capacity')
            except ValueError:pass
            assert side.read_bytes()==raw and not s.redo.exists();s.flip([0]);assert len(s.pool)==CAP
        assert hashfile(base)==bh
        print(f'pool cap {CAP}, overflow rejection, existing word update PASS',flush=True)
if __name__=='__main__':
    if len(sys.argv)>1 and sys.argv[1]=='child':
        _,_,base,p,op=sys.argv
        with Session(base,WORKER,p if op=='recover' else '') as s:
            if op=='tx':s.flip(ADDR,p)
        raise AssertionError('no cut')
    elif sys.argv[1:]==['faults-disk']:faults('/mnt/data')
    elif sys.argv[1:]==['faults-ram']:faults('/dev/shm')
    elif sys.argv[1:]==['profiles']:profiles()
    elif sys.argv[1:]==['capacity']:capacity()
