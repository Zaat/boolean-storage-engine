"""Check existing native pool and stale base recovery rejection."""
import os,pathlib,subprocess,tempfile
from test_session54 import create,ENGINE,WORKER,ADDR,die,hashfile
from session54 import Session
for mode in (3,4,5):
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        b=pathlib.Path(d)/'base';create(b,mode,3)
        subprocess.run([ENGINE,'mutate','0','2','2','3','0',str(mode),str(b)],check=True,stdout=subprocess.DEVNULL)
        bh=hashfile(b)
        with Session(b,WORKER) as s:
            n=len(s.pool);before={i:s.read(i) for i in set(ADDR)};s.flip(ADDR)
        with Session(b,WORKER) as s:
            s.flip(ADDR);assert all(s.read(i)==v for i,v in before.items())
        subprocess.run([ENGINE,'scan0','0','2','2','3','0',str(mode),str(b)],check=True,stdout=subprocess.DEVNULL)
        assert bh==hashfile(b)
        print(f'mode={mode} pre-existing native pool records={n}, reopen and native scan PASS')
with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
    b=pathlib.Path(d)/'base';create(b);side=pathlib.Path(str(b)+'.pool');raw=side.read_bytes();die(b,'redo-rename')
    st=b.stat();os.utime(b,ns=(st.st_atime_ns,st.st_mtime_ns+1000000))
    try:Session(b,WORKER);raise AssertionError('stale base')
    except ValueError:pass
    assert side.read_bytes()==raw;print('same-inode base modification with pending redo rejected PASS')
