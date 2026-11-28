"""Shared-tier reservation and constrained-storage tests; disposable data only."""
import errno, os, pathlib, subprocess, sys, tempfile
from unittest.mock import patch
from test_global_invert54 import fixture, coordinator, verify_global, complement, reject, WORKER, PLANNER
from test_inversion54 import setup, verify
from auto54 import Store
from global_auto54 import GlobalAuto
from inversion54 import Inversion
from reserve54 import provision, release, NAME, CAPACITY

POINTS=['barrier-0','barriers-ready-rename','local:0:reserve-half','local:2:reserve-sync',
        'local:2:redo-rename','local:2:half-data','local:2:cursor-rename','local:2:retire',
        'shard-done-2','local:3:half-data','global-complete-rename','barrier-removed-2',
        'receipt-removed-0','barrier-removed-0','global-finish']

def anchors(roots):
    bydev={}
    for r in roots:bydev.setdefault(r.stat().st_dev,r)
    return list(bydev.values())

def provision_shared(roots):
    for r in anchors(roots):provision(r)
    assert len(anchors(roots))==2
    assert sum((r/NAME).stat().st_blocks*512 for r in anchors(roots))==2*CAPACITY

def child(m,point,mode='0'):
    p=subprocess.run([sys.executable,'test_global_invert54.py','child',str(m),point,'run'],env=dict(os.environ,INV_RESERVE=mode),stdout=subprocess.DEVNULL)
    assert p.returncode==91,(point,p.returncode)

def cases(start,stop):
    for point in POINTS[int(start):int(stop)]:
        with tempfile.TemporaryDirectory(prefix='res54-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='res54-',dir='/dev/shm') as e:
            m,roots,before=fixture(d,e);provision_shared(roots)
            ids=[(r/NAME).stat().st_ino for r in anchors(roots)]
            with coordinator(m) as x:x.start();assert x.shared
            child(m,point)
            if pathlib.Path(str(m)+'.inversion').exists():reject(lambda:GlobalAuto(m,WORKER))
            for r in roots:
                if (r/'global-inversion').exists():reject(lambda:Store(r,WORKER));reject(lambda:Inversion(r,PLANNER,WORKER))
            if point=='barrier-removed-2':
                # Anchor 0 is still barred; dependent 2 can now mutate without cleanup reversion.
                assert (roots[0]/'global-inversion').exists()
                try:release(roots[0]);raise AssertionError('early release')
                except ValueError:pass
            with patch.dict(os.environ,INV_RESERVE='0'):
                with coordinator(m) as x:assert x.run()==(point!='global-finish');assert not x.run()
            verify_global(m,roots,[complement(b) for b in before])
            assert ids==[(r/NAME).stat().st_ino for r in anchors(roots)]
            with coordinator(m) as x:x.start();assert x.run()
            verify_global(m,roots,before)
            for r in anchors(roots):release(r)
            assert all(not (r/NAME).exists() for r in roots)
            print(point,'32 MiB reserved, exact complement/reversal, cleanup release PASS',flush=True)

def repeats():
    for point in ('local:2:half-data','local:2:cursor-rename','shard-done-2'):
        with tempfile.TemporaryDirectory(prefix='res54-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='res54-',dir='/dev/shm') as e:
            m,r,b=fixture(d,e);provision_shared(r)
            with coordinator(m) as x:x.start()
            child(m,'local:2:half-data');child(m,point,mode='1')
            with patch.dict(os.environ,INV_RESERVE='0'):
                with coordinator(m) as x:assert x.run();assert x.shared
            verify_global(m,r,[complement(v) for v in b]);print('repeat',point,'PASS',flush=True)

def reject_cases():
    for kind in ('missing','replace','payload','marker','sparse'):
        with tempfile.TemporaryDirectory(prefix='res54-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='res54-',dir='/dev/shm') as e:
            m,r,b=fixture(d,e);provision_shared(r);slot=r[0]/NAME
            with coordinator(m) as x:x.start()
            child(m,'local:2:redo-rename')
            if kind=='missing':slot.unlink()
            elif kind=='replace':
                slot.rename(r[0]/'retired');fd=os.open(slot,os.O_CREAT|os.O_RDWR|os.O_EXCL,0o600);os.posix_fallocate(fd,0,CAPACITY);os.close(fd)
            elif kind=='sparse':
                with slot.open('wb') as f:f.truncate(CAPACITY)
            else:
                target=slot if kind=='payload' else r[2]/'inversion-redo'
                with target.open('r+b') as f:v=f.read(1);f.seek(0);f.write(bytes([v[0]^1]))
            files=[a/n for a in r for n in ('base','arena','directory')];old=[f.read_bytes() for f in files]
            try:
                with coordinator(m) as x:x.run()
                raise AssertionError(kind)
            except (FileNotFoundError,ValueError):pass
            assert old==[f.read_bytes() for f in files];reject(lambda:GlobalAuto(m,WORKER))
            print(kind,'shared reservation/marker rejects, no further physical changes PASS',flush=True)

def exhaustion(root):
    # Caller supplies an isolated 32 MiB tmpfs in a private mount namespace.
    # Production 1 GiB guard must reject; only test overrides permit the tiny FS.
    root=pathlib.Path(root); assert os.statvfs(root).f_blocks*os.statvfs(root).f_frsize==32<<20
    # Initialize using copied disposable backing from normal storage; do not bypass store guards on a real store.
    import shutil
    with tempfile.TemporaryDirectory(prefix='res54-',dir='/tmp') as d:
        a=pathlib.Path(d);_,before,_,_=setup(a);shutil.copytree(a,root/'store',dirs_exist_ok=True)
    r=root/'store'
    # Rebind identities to copied disposable base/arena, preserving packed values.
    from relocate import wrap,unwrap,identity
    from session54 import atomic
    m=unwrap((r/'directory').read_bytes());s=(r/'arena').stat();m['arena']=[s.st_dev,s.st_ino];m['base']=identity((r/'base').stat());atomic(r/'directory',wrap(m))
    try:provision(r);raise AssertionError('production guard accepted tiny fs')
    except RuntimeError:pass
    fd=os.open(r/NAME,os.O_CREAT|os.O_EXCL|os.O_RDWR,0o600);os.posix_fallocate(fd,0,CAPACITY);os.fsync(fd);os.close(fd)
    print('production admission rejected actual 32 MiB filesystem; test-only guard override below',flush=True)
    files=[r/n for n in ('base','arena','directory')]
    for phase in ('before-marker','after-marker'):
        with patch.object(Inversion,'guard',lambda self:None),patch.dict(os.environ,INV_RESERVE='1'):
            with Inversion(r,PLANNER,WORKER,64) as x:x.start()
            if phase=='after-marker':
                p=subprocess.run([sys.executable,__file__,'exhaust_child',str(r)],stdout=subprocess.DEVNULL);assert p.returncode==91
            old=[f.read_bytes() for f in files]
            filler=root/'filler';fd=os.open(filler,os.O_CREAT|os.O_EXCL|os.O_RDWR,0o600)
            try:
                fs=os.statvfs(root);os.posix_fallocate(fd,0,fs.f_bavail*fs.f_frsize)
                assert os.statvfs(root).f_bavail==0
                try:
                    with Inversion(r,PLANNER,WORKER,64) as x:x.run()
                    raise AssertionError('expected ENOSPC')
                except OSError as ex:assert ex.errno==errno.ENOSPC,(phase,ex)
                assert (r/'inversion').exists()
                if phase=='before-marker':
                    assert not (r/'inversion-redo').exists() and old==[f.read_bytes() for f in files]
                else:assert (r/'inversion-redo').exists()
                reject(lambda:Store(r,WORKER))
            finally:os.close(fd);filler.unlink()
            with Inversion(r,PLANNER,WORKER,64) as x:assert x.run();assert not x.run()
        before=complement(before);verify(r,before)
        print(phase,'actual ENOSPC, barrier retained, exact resume after freeing filler PASS',flush=True)

if __name__=='__main__':
    os.environ['INV_RESERVE']='shared'
    if sys.argv[1]=='exhaust_child':
        with patch.object(Inversion,'guard',lambda self:None),patch.dict(os.environ,INV_RESERVE='1'):
            with Inversion(sys.argv[2],PLANNER,WORKER,64) as x:x.run('redo-rename')
    else:globals()[sys.argv[1]](*sys.argv[2:])
