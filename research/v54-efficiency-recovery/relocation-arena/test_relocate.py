import os,pathlib,random,subprocess,sys,tempfile,time,hashlib
from relocate import Store,wrap,unwrap,SLOT
HERE=pathlib.Path(__file__).resolve().parent
ENGINE=HERE/'staged54';WORKER=pathlib.Path(os.getenv('RELOC_WORKER',str(HERE/'reloc54')))
POINTS=['redo-write','redo-sync','redo-rename','redo-dirsync','half-slot','slot','arena-sync','directory-write','directory-sync','directory-rename','directory-dirsync','unlink','unlink-sync']
REC=POINTS[4:]
def create(root,profile=3,mode=4,limit=256):
    subprocess.run([ENGINE,'init','0','2','2',str(profile),'0',str(mode),str(root/'base')],check=True,stdout=subprocess.DEVNULL)
    with Store(root,WORKER,limit,mode):pass
def snap(s):return b''.join(s.snapshot())
def modified(raw,a):
    x=bytearray(raw)
    for b in a:x[b//8]^=1<<(b%8)
    return bytes(x)
def child(root,point,recovery=False):
    p=subprocess.run([sys.executable,__file__,'child',str(root),point,str(int(recovery))],stdout=subprocess.DEVNULL);assert p.returncode==91,(point,p.returncode)
def drain(s):
    while s.pool:assert s.compact()['removed']>0
def profiles():
    for mode in map(int,os.getenv("MODES","3,4,5").split(",")):
        for profile in map(int,os.getenv("PROFILES","0,1,2,3,4,5").split(",")):
            with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
                r=pathlib.Path(d);create(r,profile,mode);basehash=hashlib.sha256((r/'base').read_bytes()).digest();rng=random.Random(42);a=[rng.randrange(8388608) for _ in range(1000)]
                with Store(r,WORKER) as s:
                    original=snap(s);expected=modified(original,a);s.flip(a);assert snap(s)==expected;drain(s);assert snap(s)==expected;active=len(s.mapping);encoded=sum(v[2] for v in s.mapping.values());alloc=os.stat(r/'arena').st_blocks*512
                with Store(r,WORKER) as s:
                    assert snap(s)==expected;s.flip(a);drain(s);assert not s.mapping and snap(s)==original
                assert hashlib.sha256((r/'base').read_bytes()).digest()==basehash
                print(f'mode={mode} profile={profile} active={active} encoded={encoded} arena_alloc={alloc} all pool words absorbed, exact full snapshots, revert releases slots PASS',flush=True)
def faults(parent):
    for k,point in enumerate(POINTS+REC):
        repeated=k>=len(POINTS)
        with tempfile.TemporaryDirectory(dir=parent) as d:
            r=pathlib.Path(d);create(r,3,4,8);a=[0,63,64,32768,65536]
            with Store(r,WORKER) as s:before=snap(s);s.flip(a);expected=modified(before,a)
            if repeated:child(r,'half-slot');child(r,point,True)
            else:child(r,point)
            with Store(r,WORKER) as s:
                assert snap(s)==expected;assert bool(s.pool)==(not repeated and point in POINTS[:2]);s.recover();assert snap(s)==expected;drain(s);s.flip(a);drain(s);assert not s.mapping and snap(s)==before
    print(f'{parent}: {len(POINTS)} transaction + {len(REC)} repeated recovery process deaths PASS',flush=True)
def stress():
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        r=pathlib.Path(d);create(r,3,5,128);start=time.monotonic()
        with Store(r,WORKER) as s:
            original=snap(s);a=[w*64+(w%64) for w in range(65536)];total=0
            for _ in range(2):
                for j in range(0,len(a),4096):
                    s.flip(a[j:j+4096]);assert s.compact()['removed']==4096;total+=4096
                assert snap(s)==(modified(original,a) if total==65536 else original)
            assert not s.mapping and not s.pool;high=os.stat(r/'arena').st_blocks*512
            for j in range(0,len(a),4096):s.flip(a[j:j+4096]);s.compact()
            assert os.stat(r/'arena').st_blocks*512==high and snap(s)==modified(original,a)
        print(f'{total+len(a)} flips, 65536 distinct words, 48 compactions, B2b G11, no residual pool, arena highwater={high}, reused without growth, elapsed={time.monotonic()-start:.3f}s PASS',flush=True)
def capacity():
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        r=pathlib.Path(d);create(r,3,4,2)
        with Store(r,WORKER) as s:
            old=snap(s);a=[0,32768,65536];s.flip(a);v=s.compact();assert v['removed']==2 and v['blocked_frames']==1 and len(s.pool)==1 and snap(s)==modified(old,a)
            s.flip([0]);v=s.compact();assert v['released']==1 and not s.pool and len(s.mapping)==2 and snap(s)==modified(old,a[1:]);assert os.stat(r/'arena').st_size==8192
        print('2-slot hard bound, full arena preserves pending pool, freed slot reused, exact snapshot PASS',flush=True)
def reuse_faults():
    for scenario in ('rewrite','reuse'):
        for point in ('half-slot','directory-rename','unlink'):
            with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
                r=pathlib.Path(d);create(r,3,4,1)
                with Store(r,WORKER) as s:
                    before=snap(s);s.flip([0]);drain(s)
                    a=[63] if scenario=='rewrite' else [0,32768]
                    s.flip(a);expected=modified(modified(before,[0]),a)
                child(r,point)
                with Store(r,WORKER) as s:
                    assert snap(s)==expected and not s.pool and len(s.mapping)==1
                    assert os.stat(r/'arena').st_size==4096
    print('6 interrupted active-slot rewrite/reuse tests, exact full snapshots PASS',flush=True)
def small_san():
    for mode in (3,4,5):
        for profile in (0,3,4):
            with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
                r=pathlib.Path(d);create(r,profile,mode,8);a=[0,1,63,64,32768,65536]
                with Store(r,WORKER) as s:
                    old=[s.read(b) for b in a];s.flip(a);drain(s);assert [s.read(b) for b in a]==[x^1 for x in old]
                with Store(r,WORKER) as s:
                    assert [s.read(b) for b in a]==[x^1 for x in old];s.flip(a);drain(s);assert not s.mapping and [s.read(b) for b in a]==old
    print('9 sanitizer-worker targeted relocation/reopen/revert cases PASS',flush=True)
def pool_faults():
    points=[x for x in POINTS if x not in ('half-slot','slot')]
    for point in points:
        with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
            r=pathlib.Path(d);create(r,3,4,8)
            with Store(r,WORKER) as s:old=s.read(0)
            p=subprocess.run([sys.executable,__file__,'poolchild',str(r),point],stdout=subprocess.DEVNULL);assert p.returncode==91
            with Store(r,WORKER) as s:assert s.read(0)==(old if point in points[:2] else old^1)
    print(f'{len(points)} pool-only process interruptions PASS',flush=True)
def accounting():
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        r=pathlib.Path(d);create(r,3,5,256)
        with Store(r,WORKER) as s:
            initial=sum(p.stat().st_blocks*512 for p in r.iterdir() if p.is_file());rng=random.Random(42);s.flip([rng.randrange(8388608) for _ in range(1000)]);drain(s)
            after=sum(p.stat().st_blocks*512 for p in r.iterdir() if p.is_file());print(f'B2b G11 random mutations: base={os.stat(r/"base").st_blocks*512} initial_total={initial} final_total={after} arena={os.stat(r/"arena").st_blocks*512} directory={os.stat(r/"directory").st_blocks*512} retired_original_pool={os.stat(r/"base.pool").st_blocks*512} encoded={sum(v[2] for v in s.mapping.values())} slots={len(s.mapping)}',flush=True)
def rejects():
    for kind in ('checksum','identity','epoch','slot-digest','missing-write','duplicate-slot'):
        with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
            r=pathlib.Path(d);create(r,3,4,8)
            with Store(r,WORKER) as s:s.flip([0,32768])
            child(r,'redo-rename');p=r/'redo';raw=p.read_bytes();j=unwrap(raw)
            if kind=='checksum':p.write_bytes(raw[:-1]+bytes([raw[-1]^1]))
            else:
                if kind=='identity':j['after']['base'][1]+=1
                if kind=='epoch':j['after']['epoch']+=1
                if kind=='slot-digest':j['writes'][0][2]='00'*SLOT
                if kind=='missing-write':j['writes'].pop()
                if kind=='duplicate-slot':j['after']['map'][1][1]=j['after']['map'][0][1]
                p.write_bytes(wrap(j))
            before=((r/'arena').read_bytes(),(r/'directory').read_bytes())
            try:Store(r,WORKER);raise AssertionError(kind)
            except ValueError:pass
            assert before==((r/'arena').read_bytes(),(r/'directory').read_bytes())
    print('6 invalid/stale redo cases, no writes PASS',flush=True)
if __name__=='__main__':
    op=sys.argv[1]
    if op=='child':
        r,point,recovery=sys.argv[2:]
        if recovery=='1':
            orig=Store.recover;Store.recover=lambda self:orig(self,point)
            with Store(r,WORKER):pass
        else:
            with Store(r,WORKER) as s:s.compact(point)
    elif op=='poolchild':
        with Store(sys.argv[2],WORKER) as s:s.flip([0],sys.argv[3])
    elif op=='faults':faults(sys.argv[2])
    else:globals()[op]()
