import os, pathlib, sys, subprocess, tempfile, time, random, struct, hashlib
from inversion54 import Inversion, wrap, unwrap, encode_redo, decode_redo
from auto54 import Store
from test_auto54 import init, snap, modified, WORKER, ENGINE
HERE=pathlib.Path(__file__).resolve().parent
PLANNER=pathlib.Path(os.getenv('INV_PLANNER',str(HERE/'invert54')))
NEG=bytes.maketrans(bytes(range(256)),bytes(reversed(range(256))))
def complement(b):return b.translate(NEG)
def setup(r,mode=None,profile=3,groups=1):
    if mode is None:mode=int(os.getenv("TEST_MODE","5"))
    init(r,mode,profile,groups=groups)
    with Store(r,WORKER) as s:
        original=snap(s);a=[0,64,128,32768,65536,65537];s.flip(a);s.compact(force=True);s.flip([1,32768+64,100*32768]);assert s.mapping and s.pool
        return original,snap(s),len(s.mapping),len(s.pool)
def verify(r,want):
    with Store(r,WORKER) as s:assert snap(s)==want

def invert(r,frames=64):
    with Inversion(r,PLANNER,WORKER,frames) as x:
        x.start();assert x.run();return x.chunks,x.maxjournal,x.submitted

def profiles():
    for mode in map(int,os.getenv('MODES','3,4,5').split(',')):
        for profile in map(int,os.getenv('PROFILES','0,1,2,3,4,5').split(',')):
            with tempfile.TemporaryDirectory(prefix='inv54-',dir='/mnt/data') as d:
                r=pathlib.Path(d);_,before,m,p=setup(r,mode,profile);base=(r/'base').read_bytes();arena=(r/'arena').read_bytes()
                try:stats=invert(r)
                except subprocess.CalledProcessError as e:
                    if e.returncode!=3:raise
                    assert not (r/'inversion').exists() and (r/'base').read_bytes()==base and (r/'arena').read_bytes()==arena;verify(r,before);print(mode,profile,'preflight capacity rejected unchanged',flush=True);continue
                verify(r,complement(before));invert(r);verify(r,before)
                print(mode,profile,'map',m,'pool',p,'double logical inversion PASS',stats,'base byte identity',(r/'base').read_bytes()==base,flush=True)

def child(r,point,stage):
    p=subprocess.run([sys.executable,__file__,'child',str(r),point,stage],stdout=subprocess.DEVNULL);assert p.returncode==91,(point,stage,p.returncode)
def faults(parent):
    points=['redo-write','redo-sync','redo-rename','redo-dirsync','half-write','half-data','write','data-sync','cursor-write','cursor-sync','cursor-rename','cursor-dirsync','retire','retire-sync']
    for point in points:
        with tempfile.TemporaryDirectory(prefix='inv54-',dir=parent) as d:
            r=pathlib.Path(d);_,before,_,_=setup(r)
            with Inversion(r,PLANNER,WORKER,64) as x:x.start()
            child(r,point,'run')
            try:Store(r,WORKER);raise AssertionError('barrier bypass')
            except ValueError as e:assert 'inversion pending' in str(e)
            with Inversion(r,PLANNER,WORKER,64) as x:assert x.run();assert not x.run()
            verify(r,complement(before));print(parent,point,'PASS',flush=True)

def repeat(parent):
    for point in ['half-write','data-sync','cursor-rename','retire']:
        with tempfile.TemporaryDirectory(prefix='inv54-',dir=parent) as d:
            r=pathlib.Path(d);_,before,_,_=setup(r)
            with Inversion(r,PLANNER,WORKER,64) as x:x.start()
            child(r,'half-data','run');child(r,point,'run')
            with Inversion(r,PLANNER,WORKER,64) as x:assert x.run()
            verify(r,complement(before));print(parent,'repeated',point,'PASS',flush=True)

def phases(parent):
    for phase,point in [('arena','half-write'),('arena','cursor-rename'),('arena','retire'),('publish','final-plan-rename'),('publish','directory-rename'),('publish','done-rename'),('publish','finish')]:
        with tempfile.TemporaryDirectory(prefix='inv54-',dir=parent) as d:
            r=pathlib.Path(d);_,before,_,_=setup(r)
            with Inversion(r,PLANNER,WORKER,64) as x:
                x.start();assert not x.run(max_chunks=2);assert x.state()['phase']=='arena'
                if phase=='publish':assert not x.run(max_chunks=1);assert x.state()['phase']=='publish'
            child(r,point,'run')
            with Inversion(r,PLANNER,WORKER,64) as x:result=x.run();assert result==(point!='finish')
            verify(r,complement(before));print(parent,phase,point,'PASS',flush=True)

def rejects():
    for kind in ['checksum','op','range','cursor','missing','identity']:
        with tempfile.TemporaryDirectory(prefix='inv54-',dir='/mnt/data') as d:
            r=pathlib.Path(d);setup(r)
            with Inversion(r,PLANNER,WORKER,64) as x:x.start()
            child(r,'redo-rename','run');p=r/'inversion-redo';raw=p.read_bytes();j=decode_redo(raw,lambda phase,o,n:(r/("base" if phase=="base" else "arena")).read_bytes()[o:o+n])
            if kind=='checksum':p.write_bytes(raw[:-1]+bytes([raw[-1]^1]))
            else:
                if kind=='op':j['op']='0'*32
                if kind=='range':j['writes'][0][0]=0
                if kind=='cursor':j['next_cursor']=999999
                if kind=='missing':j['writes'].pop()
                if kind=='identity':
                    os.utime(r/'arena',None)
                p.write_bytes(encode_redo(j))
            before=(r/'base').read_bytes(),(r/'arena').read_bytes(),(r/'directory').read_bytes()
            try:
                with Inversion(r,PLANNER,WORKER,64) as x:x.run()
                raise AssertionError(kind)
            except ValueError:pass
            assert before==((r/'base').read_bytes(),(r/'arena').read_bytes(),(r/'directory').read_bytes());print(kind,'rejected unchanged PASS',flush=True)

def preflight_reject():
    # Force a valid ZSTD extent whose complemented encoding needs more space.
    import ctypes
    from packed54 import aligned
    from session54 import digest
    z=ctypes.CDLL('libzstd.so.1');z.ZSTD_compress.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p,ctypes.c_size_t,ctypes.c_int];z.ZSTD_compress.restype=ctypes.c_size_t
    def encode(b):
        dest=ctypes.create_string_buffer(8192);n=z.ZSTD_compress(dest,len(dest),b,len(b),1);assert n<=len(dest);return dest.raw[:n]
    rng=random.Random(901);found=None
    for k in range(2000):
        x=bytearray(4096)
        for j in range(0,len(x),64):x[j:j+64]=bytes([rng.randrange(4)])*64 if rng.randrange(4) else rng.randbytes(64)
        a,b=encode(bytes(x)),encode(complement(bytes(x)))
        if aligned(len(a))<aligned(len(b)) and len(b)<=4096:found=(bytes(x),a,b);break
        if aligned(len(b))<aligned(len(a)) and len(a)<=4096:found=(complement(bytes(x)),b,a);break
    assert found is not None,'no ZSTD growth fixture'
    raw,a,b=found
    with tempfile.TemporaryDirectory(prefix='inv54-',dir='/mnt/data') as d:
        r=pathlib.Path(d);init(r,5,3,groups=1)
        with Store(r,WORKER) as s:
            s.commit({0:(0,2,len(a),digest(a).hex())},{},[(0,a+bytes(aligned(len(a))-len(a)))],'');before=snap(s);assert before[:4096]==raw
        files=[r/'base',r/'arena',r/'directory'];hashes=[hashlib.sha256(p.read_bytes()).digest() for p in files]
        try:
            with Inversion(r,PLANNER,WORKER,64) as x:x.start()
            raise AssertionError('ZSTD growth accepted')
        except subprocess.CalledProcessError as e:assert e.returncode==3
        assert not (r/'inversion').exists() and hashes==[hashlib.sha256(p.read_bytes()).digest() for p in files];verify(r,before)
        print('ZSTD arena growth',len(a),'->',len(b),'bytes, rejected before intent, all files unchanged PASS',flush=True)

def intent_faults():
    for point in ['intent-write','intent-sync','intent-rename','intent-dirsync']:
        with tempfile.TemporaryDirectory(prefix='inv54-',dir='/mnt/data') as d:
            r=pathlib.Path(d);_,before,_,_=setup(r);child(r,point,'start')
            published=point in ('intent-rename','intent-dirsync')
            with Inversion(r,PLANNER,WORKER,64) as x:assert x.run()==published
            verify(r,complement(before) if published else before);print(point,'PASS',flush=True)

if __name__=='__main__':
    if sys.argv[1]=='child':
        _,_,r,point,stage=sys.argv
        with Inversion(r,PLANNER,WORKER,64) as x:
            if stage=='start':x.start(point)
            else:x.run(point)
    else:globals()[sys.argv[1]](*sys.argv[2:])
