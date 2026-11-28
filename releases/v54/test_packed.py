import os, pathlib, random, subprocess, sys, tempfile, time, hashlib
from packed54 import Store, wrap, unwrap, aligned
from relocate import Store as Fixed
HERE=pathlib.Path(__file__).resolve().parent
ENGINE=HERE/'staged54'; WORKER=pathlib.Path(os.getenv('RELOC_WORKER',str(HERE/'reloc54')))
POINTS=['redo-write','redo-sync','redo-rename','redo-dirsync','half-extent','extent','arena-sync','directory-write','directory-sync','directory-rename','directory-dirsync','truncate','reclaim-sync','unlink','unlink-sync']
REC=POINTS[4:]
def init(root,cls=Store,mode=5,profile=3,limit=1<<20):
    subprocess.run([ENGINE,'init','0','2','2',str(profile),'0',str(mode),str(root/'base')],check=True,stdout=subprocess.DEVNULL)
    with cls(root,WORKER,limit,mode):pass

def snap(s):return b''.join(s.snapshot())
def modified(raw,a):
    x=bytearray(raw)
    for b in a:x[b//8]^=1<<(b%8)
    return bytes(x)
def drain(s,force=True):
    while s.pool:
        r=s.compact(force=force) if isinstance(s,Store) else s.compact()
        if not r['removed']:break
    return len(s.pool)
def total(r):return sum(p.stat().st_blocks*512 for p in r.iterdir() if p.is_file())
def stats(s):return (len(s.mapping),sum(v[2] for v in s.mapping.values()),os.fstat(s.afd).st_size,os.fstat(s.afd).st_blocks*512,total(s.root),len(s.pool))
def accounting():
    for kind,cls,limit,force in [('fixed',Fixed,256,True),('packed',Store,1<<20,True),('cost-aware',Store,1<<20,False)]:
        with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
            r=pathlib.Path(d);init(r,cls,limit=limit);rng=random.Random(42);a=[rng.randrange(8388608) for _ in range(1000)]
            with cls(r,WORKER) as s:
                initial=total(r);before=snap(s);s.flip(a);drain(s,force);assert snap(s)==modified(before,a);print(kind,'random initial',initial,'active,encoded,size,allocated,total,pool',stats(s),flush=True)
            with cls(r,WORKER) as s:assert snap(s)==modified(before,a)

def stress():
    for cls,limit in [(Fixed,128),(Store,1<<20)]:
        with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
            r=pathlib.Path(d);init(r,cls,limit=limit);a=[w*64+(w%64) for w in range(65536)];t=time.monotonic()
            with cls(r,WORKER) as s:
                before=snap(s);high=[]
                for k in range(3):
                    for j in range(0,len(a),4096):
                        s.flip(a[j:j+4096]);assert not drain(s)
                    assert snap(s)==(modified(before,a) if k%2==0 else before);high.append(stats(s))
                assert not s.pool
            print(cls.__module__,'196608 flips 48 compactions',high,'elapsed',round(time.monotonic()-t,3),flush=True)
def profile():
    for mode in (3,4,5):
        for p in (0,1,2,3,4,5):
            with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
                r=pathlib.Path(d);init(r,mode=mode,profile=p,limit=2<<20);rng=random.Random(42);a=[rng.randrange(8388608) for _ in range(128)]
                with Store(r,WORKER) as s:
                    before=snap(s);s.flip(a);assert not drain(s);assert snap(s)==modified(before,a)
                with Store(r,WORKER) as s:
                    assert snap(s)==modified(before,a);s.flip(a);assert not drain(s);assert not s.mapping and snap(s)==before and os.fstat(s.afd).st_size==0
                print('profile',p,'mode',mode,'PASS',flush=True)
def child(root,point,recovery=False):
    p=subprocess.run([sys.executable,__file__,'child',str(root),point,str(int(recovery))],stdout=subprocess.DEVNULL);assert p.returncode==91,(point,p.returncode)
def faults(parent):
    for k,point in enumerate(POINTS+REC):
        if not int(os.getenv("START","0"))<=k<int(os.getenv("STOP","26")):continue
        with tempfile.TemporaryDirectory(dir=parent) as d:
            r=pathlib.Path(d);init(r);a=[0,63,64,32768,65536]
            with Store(r,WORKER) as s:before=[s.read(b) for b in a];s.flip(a)
            if k>=len(POINTS):child(r,'half-extent');child(r,point,True)
            else:child(r,point)
            with Store(r,WORKER) as s:
                assert [s.read(b) for b in a]==[x^1 for x in before];assert bool(s.pool)==(k<2);assert not drain(s);s.flip(a);assert not drain(s);assert not s.mapping and os.fstat(s.afd).st_size==0;assert [s.read(b) for b in a]==before
    print(parent,'cases',os.getenv('START','0'),os.getenv('STOP','26'),'process deaths PASS',flush=True)
def reclaim():
    # Create enough frames to yield interior whole-page holes, retain final frame.
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        r=pathlib.Path(d);init(r);a=[i*32768 for i in range(32)]
        with Store(r,WORKER) as s:
            old=snap(s);s.flip(a);assert not drain(s);before=stats(s);s.flip(a[2:30]);assert not drain(s);after=stats(s);assert snap(s)==modified(old,a[:2]+a[30:]);assert after[3]<before[3] and after[2]==before[2]
            print('interior reclaim',before,after,flush=True)
        # Separate interrupted physical reclaim; punch occurs only after metadata publication.
    for point in ('truncate','punch','reclaim-sync'):
        with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
            r=pathlib.Path(d);init(r);a=[i*32768 for i in range(32)]
            with Store(r,WORKER) as s:
                original=snap(s);s.flip(a);assert not drain(s);s.flip(a[2:30]);expected=modified(original,a[:2]+a[30:])
            child(r,point)
            with Store(r,WORKER) as s:assert snap(s)==expected and not s.pool
    print('three interrupted reclamation cases PASS',flush=True)
def bounds():
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        r=pathlib.Path(d);init(r,limit=4096)
        with Store(r,WORKER) as s:
            a=[i*32768 for i in range(8)];old=snap(s);s.flip(a);v=s.compact(force=True);assert v['blocked_frames']>0 and s.pool and snap(s)==modified(old,a);assert os.fstat(s.afd).st_size<=4096
            print('bounded arena',v,'pending',len(s.pool),flush=True)
    for kind in ('checksum','overlap','missing','stale'):
        with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
            r=pathlib.Path(d);init(r)
            with Store(r,WORKER) as s:s.flip([0,32768]);
            child(r,'redo-rename');p=r/'redo';raw=p.read_bytes();j=unwrap(raw)
            if kind=='checksum':p.write_bytes(raw[:-1]+bytes([raw[-1]^1]))
            else:
                if kind=='overlap':j['after']['map'][1][1]=j['after']['map'][0][1]
                if kind=='missing':j['writes'].pop()
                if kind=='stale':j['after']['epoch']+=1
                p.write_bytes(wrap(j))
            before=((r/'arena').read_bytes(),(r/'directory').read_bytes())
            try:Store(r,WORKER);raise AssertionError(kind)
            except ValueError:pass
            assert before==((r/'arena').read_bytes(),(r/'directory').read_bytes())
    print('four invalid redo cases, no writes PASS',flush=True)
def rewrite():
    for point in ('half-extent','directory-rename','reclaim-sync'):
        for grow in (False,True):
            with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
                r=pathlib.Path(d);init(r);a=[0];more=[w*64+5 for w in range(1,512)] if grow else [1]
                with Store(r,WORKER) as s:
                    old=snap(s);s.flip(a);assert not drain(s);prev=s.mapping[0];s.flip(more);expected=modified(old,a+more)
                child(r,point)
                with Store(r,WORKER) as s:
                    assert snap(s)==expected and not s.pool
                    if grow:assert s.mapping[0][0]!=prev[0] and s.mapping[0][2]>prev[2]
    print('six interrupted extent rewrite/growth cases PASS',flush=True)
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        r=pathlib.Path(d);init(r)
        with Store(r,WORKER) as s:
            old=snap(s);a=[0,32768,65536];s.flip(a);assert not drain(s);first=s.mapping[0][0];s.flip([0]);assert not drain(s);s.flip([98304]);assert not drain(s);assert s.mapping[3][0]==first and snap(s)==modified(old,a[1:]+[98304])
        print('committed free extent reused before extending arena PASS',flush=True)
if __name__=='__main__':
    op=sys.argv[1]
    if op=='child':
        r,point,recovery=sys.argv[2:]
        if recovery=='1':
            orig=Store.recover;Store.recover=lambda self:orig(self,point)
            with Store(r,WORKER):pass
        else:
            with Store(r,WORKER) as s:s.compact(point,force=True)
    elif op=='faults':faults(sys.argv[2])
    else:globals()[op]()
