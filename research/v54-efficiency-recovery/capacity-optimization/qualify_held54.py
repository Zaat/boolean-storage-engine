"""Staged, disposable 67.51B B2b unified qualification with held tmpfs payload.
No replay of uncertain non-idempotent init/mutation. Only inversion has resumable chunks.
Use guarded_monitor54.py for each foreground step; preserve logs separately.
"""
import collections,csv,glob,json,os,pathlib,sys,time
from auto54 import Store
from global_auto54 import GlobalAuto
from global_invert54 import GlobalInversion
from session54 import encode_pool,atomic
from reserve54 import provision,NAME
from test_resource54 import anchors
from qualify_global54 import HERE,G,mix,stage
from monitor54 import mem,avail,events
from tier54 import DISK_FLOOR,TMPFS_FLOOR,MEMORY_FLOOR
D=pathlib.Path('/mnt/data/v54-capacity-held-test');R=pathlib.Path('/dev/shm/v54-capacity-held-test')
SIZES=(4096,8000,4000);TOTAL=sum(SIZES);BITS=TOTAL*G;SEED=0;MODE=5;M=1<<20
ITEMS=[];first=0
for i,n in enumerate(SIZES):
    ITEMS.append(dict(first=first,groups=n,root=str((D if i==0 else R)/f'shard-{i}')));first+=n
MAN=D/'manifest.json';WORKER=HERE/'reloc54';PLANNER=HERE/'invert54'
FLIPS=[mix(j+12354789)%BITS for j in range(4000)];FLIPS[:5]=[0,BITS-1,G-1,G,mix(5+12354789)%BITS]
READS=FLIPS+[mix(j+0xF5ED2E3)%BITS for j in range(4096)];PARITY=collections.Counter(FLIPS)
ROOTS=[pathlib.Path(x['root']) for x in ITEMS]

def marker(name,data):atomic(D/name,json.dumps(data,sort_keys=True).encode())
def setup():
    D.mkdir(exist_ok=False);R.mkdir(exist_ok=False)
    marker('manifest.json',dict(schema=2,shards=ITEMS));marker('test-owner.json',dict(bits=BITS,seed=SEED,mode=MODE))
    print('HELD SETUP',BITS,'bits',flush=True)
def check():
    assert json.loads(MAN.read_text())==dict(schema=2,shards=ITEMS)
    assert json.loads((D/'test-owner.json').read_text())==dict(bits=BITS,seed=SEED,mode=MODE)

def init(i):
    check();i=int(i);x=ITEMS[i];r=ROOTS[i];r.mkdir(exist_ok=False)
    rows=[tuple(map(int,row)) for p in sorted(glob.glob('qualification/range-*.csv')) for row in csv.reader(open(p))]
    assert len(rows)==170470 and rows[x['first']][0]==x['first']
    predicted=32+sum(row[2]+1024 for row in rows[x['first']:x['first']+x['groups']]);bound=(predicted+4095)//4096*4096+M
    # Full payload admission retains hard floors, 128 MiB extra and workspace.
    if i:assert avail('/dev/shm')>bound+TMPFS_FLOOR+128*M+64*M and mem()+bound+MEMORY_FLOOR+256*M<int(pathlib.Path('/sys/fs/cgroup/memory.max').read_text())
    else:assert avail('/mnt/data')>bound+DISK_FLOOR+128*M+64*M
    del rows
    t=stage('staged54','init',r,x['first'],x['groups'],TOTAL,SEED,MODE)
    with Store(r,WORKER,M,MODE):pass
    assert (r/'base').stat().st_size==predicted and (r/'base').stat().st_blocks*512<=bound
    marker(f'init-{i}.json',dict(length=predicted,allocated=(r/'base').stat().st_blocks*512,seconds=t))
    print('HELD INIT PASS',i,json.dumps(json.loads((D/f'init-{i}.json').read_text())),flush=True)

def mutate():
    check();assert not (D/'mutating').exists() and all((D/f'init-{i}.json').exists() for i in range(len(ROOTS)))
    marker('mutating',{'started':True})
    with GlobalAuto(MAN,WORKER,max_open=1) as x:
        before=x.read_many(READS)
        for i,it in enumerate(ITEMS):
            assert not x._session(i).pool
            a=[b for b in FLIPS if it['first']*G<=b<(it['first']+it['groups'])*G];x.flip(a)
        after=x.read_many(READS);assert after==[v^(PARITY[b]&1) for b,v in zip(READS,before)]
    marker('mutated.json',after);print('HELD MUTATE PASS',len(FLIPS),'flips',len(set(b//64 for b in FLIPS)),'distinct words',len(READS),'reads per pass',flush=True)

def scan(phase,i):
    check();i=int(i);assert phase in ('scan0','scan1') and (D/'mutated.json').exists();it=ITEMS[i];r=ROOTS[i]
    with GlobalAuto(MAN,WORKER,max_open=1) as x:
        s=x._session(i);assert not s.mapping and len(s.pool)==len({b//64 for b in FLIPS if it['first']*G<=b<(it['first']+it['groups'])*G})
        p=r/'verify.pool';p.write_bytes(encode_pool(s.pool,s.bits//64))
        try:t=stage('verify54',phase,r,it['first'],it['groups'],TOTAL,SEED,MODE,p)
        finally:p.unlink()
    marker(f'{phase}-{i}.json',dict(seconds=t));print('HELD SCAN PASS',phase,i,flush=True)

def start():
    check();assert all((D/f'scan0-{i}.json').exists() for i in range(len(ROOTS)));assert not (D/'started.json').exists()
    os.environ['INV_RESERVE']='shared'
    for r in anchors(ROOTS):provision(r)
    t=time.monotonic()
    with GlobalInversion(MAN,PLANNER,WORKER) as x:x.start()
    marker('started.json',dict(seconds=time.monotonic()-t));print('HELD PREFLIGHT PASS',flush=True)

def step(chunks):
    check();assert (D/'started.json').exists();assert not (D/'inverted.json').exists();os.environ['INV_RESERVE']='shared'
    with GlobalInversion(MAN,PLANNER,WORKER) as x:
        assert x.statepath.exists();done=x.run(max_chunks=int(chunks));stats=dict(done=done,chunks=x.chunks,peak_journal=x.maxjournal,journal_total=x.journal_total,cursor=None if done else x.state()['cursor'])
        if done:marker('inverted.json',stats)
    print('HELD STEP',json.dumps(stats),flush=True)

def finish():
    check();assert (D/'inverted.json').exists() and all((D/f'scan1-{i}.json').exists() for i in range(len(ROOTS)))
    with GlobalAuto(MAN,WORKER,max_open=1) as x:assert x.read_many(READS)==[v^1 for v in json.loads((D/'mutated.json').read_text())]
    allocated=[(r/'base').stat().st_blocks*512 for r in ROOTS];assert allocated==[json.loads((D/f'init-{i}.json').read_text())['allocated'] for i in range(len(ROOTS))]
    all_alloc=[sum(p.stat().st_blocks*512 for p in r.iterdir() if p.is_file()) for r in ROOTS]
    print('HELD PASS',json.dumps(dict(bits=BITS,disk_bits=SIZES[0]*G,ram_bits=sum(SIZES[1:])*G,shards=3,requests=4000,distinct_words=len({b//64 for b in FLIPS}),api_reads_per_pass=len(READS),base_alloc=sum(allocated),disk_base=allocated[0],ram_base=sum(allocated[1:]),all_alloc=all_alloc,reserved=sum((r/NAME).stat().st_blocks*512 for r in anchors(ROOTS)),events=events())),flush=True)

if __name__=='__main__':globals()[sys.argv[1]](*sys.argv[2:])
