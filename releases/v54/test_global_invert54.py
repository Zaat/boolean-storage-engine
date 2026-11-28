"""Independent process-death and full snapshot tests for global inversion."""
import json, os, pathlib, subprocess, sys, tempfile, time
from global_invert54 import GlobalInversion
from global_auto54 import GlobalAuto
from inversion54 import Inversion, wrap, unwrap
from auto54 import Store
from test_inversion54 import setup, verify, complement, PLANNER, WORKER
from test_auto54 import snap

G=4194304

def fixture(d,e,n=4):
    roots=[];before=[];items=[]
    for i in range(n):
        r=pathlib.Path(d if i%2==0 else e)/f'shard-{i}';r.mkdir()
        _,b,_,_=setup(r,mode=(3+i%3 if not os.getenv("TEST_MODE") else int(os.getenv("TEST_MODE"))),profile=(3,0,4,2)[i%4]);before.append(b);roots.append(r)
        items.append(dict(first=i,groups=1,root=str(r)))
    m=pathlib.Path(d)/'manifest.json';m.write_text(json.dumps(dict(schema=2,shards=items)))
    return m,roots,before

def coordinator(m):return GlobalInversion(m,PLANNER,WORKER,frames=64)

def child(m,point,stage='run'):
    p=subprocess.run([sys.executable,__file__,'child',str(m),point,stage],stdout=subprocess.DEVNULL)
    assert p.returncode==91,(point,stage,p.returncode)

def reject(fn):
    try:
        x=fn();x.close()
    except (ValueError,BlockingIOError):return
    raise AssertionError('pending access accepted')

def verify_global(m,roots,wants):
    for r,w in zip(roots,wants):verify(r,w)
    with GlobalAuto(m,WORKER,max_open=1) as g:
        a=[i*G+b for i in range(len(roots)) for b in (0,1,63,64,32767,32768,G-1)]
        a=a[::-1]+a[:3]
        assert g.read_many(a)==[(wants[b//G][(b%G)//8]>>((b%G)%8))&1 for b in a]
    assert not pathlib.Path(str(m)+'.inversion').exists()
    assert all(not (r/n).exists() for r in roots for n in ('global-inversion','inversion','inversion-redo'))

def correctness():
    with tempfile.TemporaryDirectory(prefix='ginv-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='ginv-',dir='/dev/shm') as e:
        m,roots,before=fixture(d,e);t=time.monotonic()
        bases=[(r/'base').read_bytes() for r in roots]
        with coordinator(m) as x:
            x.start();assert x.run();assert not x.run();print('first global inversion',x.bits,'bits',x.chunks,'chunks',x.maxjournal,'peak journal bytes',flush=True)
        verify_global(m,roots,[complement(b) for b in before])
        with coordinator(m) as x:x.start();assert x.run()
        verify_global(m,roots,before)
        assert bases==[(r/'base').read_bytes() for r in roots]
        print('4 mixed-tier shards, 16,777,216 bits, double complement exact full snapshots, base byte identity, 31 grouped reads/orientation, elapsed',round(time.monotonic()-t,3),'PASS',flush=True)

def faults(points):
    for point in points:
        with tempfile.TemporaryDirectory(prefix='ginv-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='ginv-',dir='/dev/shm') as e:
            m,roots,before=fixture(d,e,2)
            if point.startswith('global-intent'):
                child(m,point,'start')
                if point in ('global-intent-write','global-intent-sync'):
                    with coordinator(m) as x:assert not x.run()
                    verify_global(m,roots,before);print(point,'PASS',flush=True);continue
            else:
                with coordinator(m) as x:x.start()
                child(m,point)
            pending=pathlib.Path(str(m)+'.inversion').exists()
            if pending:reject(lambda:GlobalAuto(m,WORKER))
            for r in roots:
                if (r/'global-inversion').exists():
                    reject(lambda:Store(r,WORKER));reject(lambda:Inversion(r,PLANNER,WORKER))
            with coordinator(m) as x:assert x.run()==pending;assert not x.run()
            verify_global(m,roots,[complement(b) for b in before]);print(point,'PASS',flush=True)

def repeated():
    for point in ('local:1:half-data','local:1:cursor-rename','shard-done-1','global-complete-rename','receipt-removed-0'):
        with tempfile.TemporaryDirectory(prefix='ginv-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='ginv-',dir='/dev/shm') as e:
            m,roots,before=fixture(d,e,2)
            with coordinator(m) as x:x.start()
            child(m,'local:1:half-data');child(m,point)
            reject(lambda:GlobalAuto(m,WORKER))
            with coordinator(m) as x:assert x.run();assert not x.run()
            verify_global(m,roots,[complement(b) for b in before]);print('repeated',point,'PASS',flush=True)

def rejects():
    for kind in ('manifest','unmarked-change','marker','cursor','missing-receipt','lock','duplicate'):
        with tempfile.TemporaryDirectory(prefix='ginv-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='ginv-',dir='/dev/shm') as e:
            m,roots,before=fixture(d,e,2);state=pathlib.Path(str(m)+'.inversion')
            if kind=='lock':
                with Store(roots[1],WORKER):reject(lambda:coordinator(m))
                assert not state.exists();verify_global(m,roots,before)
            elif kind=='duplicate':
                obj=json.loads(m.read_text());obj['shards'][1]['root']=str(roots[0]);m.write_text(json.dumps(obj));reject(lambda:coordinator(m));assert not state.exists()
            else:
                with coordinator(m) as x:x.start()
                if kind=='manifest':m.write_text(m.read_text()+' ')
                if kind=='unmarked-change':
                    child(m,'barrier-0')
                    with Store(roots[1],WORKER) as x:x.flip([1])
                if kind=='marker':
                    child(m,'barriers-ready-rename');p=roots[0]/'global-inversion';s=unwrap(p.read_bytes());s['op']='0'*32;p.write_bytes(wrap(s))
                if kind=='cursor':
                    child(m,'barriers-ready-rename');s=unwrap(state.read_bytes());s['cursor']=1;state.write_bytes(wrap(s))
                if kind=='missing-receipt':
                    child(m,'shard-committed-0');(roots[0]/'inversion').unlink()
                files=[r/n for r in roots for n in ('base','arena','directory')];old=[p.read_bytes() for p in files]
                try:
                    with coordinator(m) as x:x.run()
                    raise AssertionError(kind)
                except ValueError:pass
                assert old==[p.read_bytes() for p in files]
            print(kind,'reject without data writes PASS',flush=True)

def cleanup_write():
    with tempfile.TemporaryDirectory(prefix='ginv-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='ginv-',dir='/dev/shm') as e:
        m,roots,before=fixture(d,e,2)
        with coordinator(m) as x:x.start()
        child(m,'barrier-removed-0')
        reject(lambda:GlobalAuto(m,WORKER))
        expected=[complement(b) for b in before]
        with Store(roots[0],WORKER) as x:
            oldsize=(roots[0]/'arena').stat().st_size
            x.flip([10*32768]);x.compact(force=True)
            assert (roots[0]/'arena').stat().st_size!=oldsize
        a=bytearray(expected[0]);a[10*32768//8]^=1;expected[0]=bytes(a)
        with coordinator(m) as x:assert x.run();assert not x.run()
        verify_global(m,roots,expected);print('cleanup replay preserves new mutations on already released shard PASS',flush=True)

def lost_ram():
    import shutil
    with tempfile.TemporaryDirectory(prefix='ginv-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='ginv-',dir='/dev/shm') as e:
        m,roots,before=fixture(d,e,2)
        with coordinator(m) as x:x.start()
        child(m,'local:1:half-data')
        files=[roots[0]/n for n in ('base','arena','directory')];old=[p.read_bytes() for p in files]
        shutil.rmtree(roots[1])  # intentional loss of disposable RAM shard
        try:
            with coordinator(m) as x:x.run()
            raise AssertionError('missing RAM silently accepted')
        except FileNotFoundError:pass
        assert old==[p.read_bytes() for p in files]
        reject(lambda:GlobalAuto(m,WORKER));reject(lambda:Store(roots[0],WORKER))
        print('missing RAM shard fails closed, no reconstruction, disk unchanged, barrier retained PASS',flush=True)

POINTS=['global-intent-write','global-intent-sync','global-intent-rename','global-intent-dirsync','barrier-write','barrier-sync','barrier-rename','barrier-dirsync','barrier-0','barriers-ready-rename','local:0:intent-rename','local:0:half-data','local:0:directory-rename','shard-done-0','global-cursor-rename','shard-committed-0','local:1:half-data','local:1:done-rename','shard-done-1','global-complete-rename','receipt-removed-0','barrier-removed-0','receipt-removed-1','barrier-removed-1','global-finish']
if __name__=='__main__':
    op=sys.argv[1]
    if op=='child':
        with coordinator(sys.argv[2]) as x:
            if sys.argv[4]=='start':x.start(sys.argv[3])
            else:x.run(sys.argv[3])
    elif op=='faults':faults(POINTS[int(sys.argv[2]):int(sys.argv[3])])
    else:globals()[op]()
