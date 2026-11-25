import os,pathlib,random,subprocess,sys,tempfile,time,json
from session54 import Session,BATCH
from compact54 import Compactor,digest
ENGINE=os.getenv('ENGINE','/tmp/staged54');WORKER=os.getenv('WORKER','/tmp/session54');HELPER=os.getenv('HELPER','/tmp/compact54')
DUMP=os.getenv("DUMP","/tmp/dump54")
def snapshot(base):return subprocess.check_output([DUMP,str(base)])
POINTS=['redo-write','redo-sync','redo-rename','redo-dirsync','half-frame','frame','half-index','index','base-sync','pool-write','pool-sync','pool-rename','pool-dirsync','unlink','unlink-sync']
REC=POINTS[4:]
def create(base,profile=0,mode=4):
    subprocess.run([ENGINE,'init','0','2','2',str(profile),'0',str(mode),str(base)],check=True,stdout=subprocess.DEVNULL)
def compact_all(base):
    cur=0;stats=[0,0,0]
    with Compactor(base) as c:
        while cur is not None:
            d=c.compact(HELPER,cur);cur=d['next'];stats=[a+b for a,b in zip(stats,[d['frames'],d['fit'],d['removed']])]
    return stats
def fullcheck(base,profile,mode):
    subprocess.run([ENGINE,'scan0','0','2','2',str(profile),'0',str(mode),str(base)],check=True,env=dict(os.environ,V52_UNMUTATED='1'),stdout=subprocess.DEVNULL)
def run_child(base,point,recovery=False):
    p=subprocess.run([sys.executable,__file__,'child',str(base),point,str(int(recovery))],stdout=subprocess.DEVNULL)
    assert p.returncode==91,(point,p.returncode)
def faults(parent):
    for j,point in enumerate(POINTS+REC):
        with tempfile.TemporaryDirectory(dir=parent) as t:
            base=pathlib.Path(t)/'base';create(base);addr=[0,63,64,32768,65536,8388607]
            with Session(base,WORKER) as s:
                want={b:s.read(b)^1 for b in addr};s.flip(addr)
            if j<len(POINTS):run_child(base,point)
            else:run_child(base,'half-frame');run_child(base,point,True)
            if pathlib.Path(str(base)+'.compact-redo').exists():
                try:Session(base,WORKER);raise AssertionError('pending accepted')
                except ValueError:pass
            with Compactor(base) as c:c.recover();c.recover()
            with Session(base,WORKER) as s:
                assert all(s.read(b)==v for b,v in want.items());assert len(s.pool)==(5 if j<2 else 0),(point,len(s.pool));s.flip(addr)
            fullcheck(base,0,4)
    print(f'{parent} {len(POINTS)} transaction cuts, {len(REC)} repeated recovery cuts, complete native scans PASS',flush=True)
def profiles():
    for mode in (3,4,5):
        for profile in range(6):
            with tempfile.TemporaryDirectory(dir='/mnt/data') as t:
                base=pathlib.Path(t)/'base';create(base,profile,mode);initial=base.stat().st_blocks;size=base.stat().st_size
                rng=random.Random(42);addr=sorted(set(rng.randrange(8388608) for _ in range(1000)));controls=[rng.randrange(8388608) for _ in range(100)]
                original=bytearray(snapshot(base));expected=bytearray(original)
                for b in addr:expected[b//8]^=1<<(b%8)
                with Session(base,WORKER) as s:
                    want={b:s.read(b) for b in addr+controls};s.flip(addr)
                assert snapshot(base)==expected
                st=compact_all(base);assert snapshot(base)==expected
                with Session(base,WORKER) as s:
                    assert all(s.read(b)==(v^(b in addr)) for b,v in want.items());s.flip(addr)
                fullcheck(base,profile,mode);assert snapshot(base)==original;assert base.stat().st_size==size and base.stat().st_blocks==initial
                subprocess.run([ENGINE,'invert','0','2','2',str(profile),'0',str(mode),str(base)],check=True,stdout=subprocess.DEVNULL)
                subprocess.run([ENGINE,'scan1','0','2','2',str(profile),'0',str(mode),str(base)],check=True,env=dict(os.environ,V52_UNMUTATED='1'),stdout=subprocess.DEVNULL)
                assert snapshot(base)==bytes(x^255 for x in original) and base.stat().st_blocks==initial
                print(f'mode={mode} profile={profile} frames={st[0]} fit={st[1]} removed={st[2]} exact full snapshot before/after, no allocation growth, physical inversion and both native orientations PASS',flush=True)
def sustained():
    with tempfile.TemporaryDirectory(dir='/mnt/data') as t:
        base=pathlib.Path(t)/'base';create(base);initial=base.stat().st_blocks;size=base.stat().st_size;start=time.monotonic();total=0
        for reverse in (False,True):
            for first in range(0,65536,8192):
                a=[w*64+(w%64) for w in range(first,first+8192)]
                with Session(base,WORKER) as s:
                    before={b:s.read(b) for b in a[::64]}
                    for j in range(0,len(a),BATCH):s.flip(a[j:j+BATCH])
                st=compact_all(base);assert st[2]==8192,st
                with Session(base,WORKER) as s:assert not s.pool and all(s.read(b)==v^1 for b,v in before.items())
                total+=len(a)
        fullcheck(base,0,4);assert base.stat().st_size==size and base.stat().st_blocks==initial
        print(f'{total} flips, 65536 distinct words, 16 compactions, zero residual pool, no base growth, {time.monotonic()-start:.3f}s, complete native scan PASS',flush=True)
def rejects():
    for kind in ('checksum','identity','stale-pool','stale-frame','frame-range','pool-removal'):
        with tempfile.TemporaryDirectory(dir='/mnt/data') as t:
            base=pathlib.Path(t)/'base';create(base)
            with Session(base,WORKER) as s:s.flip([0,32768])
            run_child(base,'redo-rename');rp=pathlib.Path(str(base)+'.compact-redo');side=pathlib.Path(str(base)+'.pool');raw=rp.read_bytes();j=json.loads(raw[:-32])
            if kind=='checksum':rp.write_bytes(raw[:-1]+bytes([raw[-1]^1]))
            elif kind=='stale-pool':
                from session54 import encode_pool
                side.write_bytes(encode_pool({3:123},8388608//64))
            elif kind=='stale-frame':
                with open(base,'r+b') as f:
                    import struct
                    off=struct.unpack('<I',bytes.fromhex(j['frames'][0][1])[:4])[0];f.seek(off);v=f.read(1)[0];f.seek(off);f.write(bytes([v^127]))
            else:
                if kind=='identity':j['identity'][1]+=1
                elif kind=='frame-range':j['frames'][0][0]=256
                elif kind=='pool-removal':j['pool_after']=j['pool_before']
                b=json.dumps(j).encode();rp.write_bytes(b+digest(b))
            before=(base.read_bytes(),side.read_bytes())
            with Compactor(base) as c:
                try:c.recover();raise AssertionError(kind)
                except ValueError:pass
            assert (base.read_bytes(),side.read_bytes())==before
    print('6 malformed/stale journal rejection cases, no writes PASS',flush=True)
if __name__=='__main__':
    if sys.argv[1]=='child':
        _,_,base,point,recovery=sys.argv
        with Compactor(base) as c:
            if recovery=='1':c.recover(point)
            else:c.compact(HELPER,wanted=point)
        raise AssertionError('no cut')
    if sys.argv[1]=='profiles':profiles()
    if sys.argv[1]=='sustained':sustained()
    if sys.argv[1]=='disk':faults('/mnt/data')
    if sys.argv[1]=='ram':faults('/dev/shm')

    if sys.argv[1]=="rejects":rejects()
