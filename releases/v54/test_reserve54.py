"""Test real V54 stores and independent process deaths with reserved redo."""
import os
import pathlib
import subprocess
import sys
import tempfile
from inversion54 import Inversion
from test_inversion54 import setup, verify, complement, PLANNER, WORKER
from test_global_invert54 import fixture, coordinator, verify_global
from reserve54 import provision, release, CAPACITY, NAME, MARK

POINTS = ['reserve-half','reserve-write','reserve-sync','redo-write','redo-sync',
          'redo-rename','redo-dirsync','half-data','data-sync','cursor-rename',
          'retire','retire-sync']

def child(root, point):
    p = subprocess.run([sys.executable,__file__,'child',str(root),point],
                       stdout=subprocess.DEVNULL)
    assert p.returncode == 91, (point,p.returncode)

def faults(parent, start=0, stop=len(POINTS)):
    for point in POINTS[start:stop]:
        with tempfile.TemporaryDirectory(prefix='reserve54-',dir=parent) as d:
            root = pathlib.Path(d)
            _,before,_,_ = setup(root)
            provision(root)
            st = (root/NAME).stat()
            assert st.st_blocks*512 >= CAPACITY and st.st_size == CAPACITY
            with Inversion(root,PLANNER,WORKER,64) as x: x.start()
            child(root,point)
            # Resume without the configuration switch too: on-disk marker dispatches correctly.
            os.environ['INV_RESERVE']='0'
            try:
                with Inversion(root,PLANNER,WORKER,64) as x: assert x.reserved; assert x.run(); assert not x.run()
            finally: os.environ['INV_RESERVE']='1'
            verify(root,complement(before))
            with Inversion(root,PLANNER,WORKER,64) as x: x.start(); assert x.run()
            verify(root,before)
            st2=(root/NAME).stat()
            assert (st2.st_ino,st2.st_size,st2.st_blocks)==(st.st_ino,st.st_size,st.st_blocks)
            print(parent,point,'PASS',flush=True)

def rejects():
    for kind in ('missing','sparse','payload','marker','replacement'):
        with tempfile.TemporaryDirectory(prefix='reserve54-',dir='/mnt/data') as d:
            root=pathlib.Path(d);_,before,_,_=setup(root);provision(root)
            with Inversion(root,PLANNER,WORKER,64) as x:x.start()
            child(root,'redo-rename');p=root/NAME;marker=root/'inversion-redo'
            assert marker.stat().st_size==MARK.size
            if kind=='missing':p.unlink()
            elif kind=='sparse':
                with p.open('wb') as f:f.truncate(CAPACITY)
            elif kind=='payload':
                with p.open('r+b') as f:b=f.read(1);f.seek(0);f.write(bytes([b[0]^1]))
            elif kind=='marker':
                b=bytearray(marker.read_bytes());b[-1]^=1;marker.write_bytes(b)
            elif kind=='replacement':
                p.rename(root/'retired-reserve');fd=os.open(p,os.O_CREAT|os.O_RDWR,0o600);os.posix_fallocate(fd,0,CAPACITY);os.close(fd)
            files=[root/n for n in ('base','arena','directory')];old=[p.read_bytes() for p in files]
            try:
                with Inversion(root,PLANNER,WORKER,64) as x:x.run()
                raise AssertionError(kind)
            except (ValueError,FileNotFoundError):pass
            assert old==[p.read_bytes() for p in files]
            print(kind,'reject without data writes PASS',flush=True)

def global_admission():
    with tempfile.TemporaryDirectory(prefix='reserve54-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='reserve54-',dir='/dev/shm') as e:
        m,roots,before=fixture(d,e,2)
        provision(roots[0])
        try:
            with coordinator(m) as x:x.start()
            raise AssertionError('missing reservation accepted')
        except FileNotFoundError:pass
        verify_global(m,roots,before)
        provision(roots[1])
        with coordinator(m) as x:x.start()
        (roots[1]/NAME).unlink()
        files=[r/n for r in roots for n in ('base','arena','directory')];old=[p.read_bytes() for p in files]
        try:
            with coordinator(m) as x:x.run()
            raise AssertionError('lost reservation accepted')
        except FileNotFoundError:pass
        assert old==[p.read_bytes() for p in files]
        print('missing slot rejects before intent; lost bound slot rejects before physical writes PASS',flush=True)

def lifecycle():
    with tempfile.TemporaryDirectory(prefix='reserve54-',dir='/mnt/data') as d:
        root=pathlib.Path(d);_,before,_,_=setup(root);provision(root)
        with Inversion(root,PLANNER,WORKER,64) as x:x.start()
        try:release(root);raise AssertionError('released pending slot')
        except ValueError:pass
        with Inversion(root,PLANNER,WORKER,64) as x:assert x.run()
        assert (root/NAME).stat().st_blocks*512==CAPACITY
        release(root);assert not (root/NAME).exists();verify(root,complement(before))
        print('pending release rejected; 16 MiB slot returned after completion PASS',flush=True)

def globaltest():
    with tempfile.TemporaryDirectory(prefix='reserve54-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='reserve54-',dir='/dev/shm') as e:
        m,roots,before=fixture(d,e,4)
        for r in roots:provision(r)
        with coordinator(m) as x:x.start()
        p=subprocess.run([sys.executable,'test_global_invert54.py','child',str(m),'local:1:half-data','run']);assert p.returncode==91
        os.environ['INV_RESERVE']='0'
        try:
            with coordinator(m) as x:assert x.run();assert not x.run();assert x.reserved
        finally:os.environ['INV_RESERVE']='1'
        verify_global(m,roots,[complement(b) for b in before])
        print('four mixed-tier shards, reserved redo interrupted in second shard; exact snapshots, physical slot bytes',sum((r/NAME).stat().st_blocks*512 for r in roots),'PASS',flush=True)

if __name__=='__main__':
    os.environ['INV_RESERVE']='1'
    op=sys.argv[1]
    if op=='child':
        with Inversion(sys.argv[2],PLANNER,WORKER,64) as x:x.run(sys.argv[3])
    elif op=='faults':faults(sys.argv[2],int(sys.argv[3]),int(sys.argv[4]))
    else:globals()[op]()
