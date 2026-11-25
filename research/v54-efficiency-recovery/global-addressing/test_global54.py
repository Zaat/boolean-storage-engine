"""Real mixed-tier stores; all temporary payloads removed on completion."""
import hashlib,json,os,pathlib,random,subprocess,sys,tempfile,time
from global54 import GlobalSession,GROUP_BITS,MAX_READS
from session54 import Session
ENGINE=os.environ.get('ENGINE','/tmp/v54global-src/staged54')
WORKER=os.environ.get('WORKER','/tmp/v54global-src/session54')
def create(p,first,n,total,mode):
    subprocess.run([ENGINE,'init',str(first),str(n),str(total),'3','0',str(mode),str(p)],check=True,stdout=subprocess.DEVNULL)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def reject(fn,exc=(ValueError,FileNotFoundError)):
    try:fn()
    except exc:return
    raise AssertionError('accepted invalid input')
def manifest(p,shards):p.write_text(json.dumps({'schema':1,'shards':shards}))
def rss(pid):
    for line in pathlib.Path(f'/proc/{pid}/status').read_text().splitlines():
        if line.startswith('VmRSS:'):return int(line.split()[1])
    return 0
def test():
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d,tempfile.TemporaryDirectory(dir='/dev/shm') as r:
        root=pathlib.Path(d);ram=pathlib.Path(r);m=root/'manifest.json';groups=[2,3,2,3];modes=[3,4,5,4];paths=[root/'a',ram/'b',root/'c',ram/'d'];first=0;shards=[]
        for p,n,mode in zip(paths,groups,modes):
            create(p,first,n,sum(groups),mode);shards.append({'first':first,'groups':n,'path':str(p)});first+=n
        manifest(m,shards);total=first*GROUP_BITS;starts=[x['first']*GROUP_BITS for x in shards];rng=random.Random(44)
        a=[0,total-1]+[s+x for s in starts for x in (0,63,64,32767)]+[s-1 for s in starts[1:]]+[rng.randrange(total) for _ in range(500)];a+=a[:17]
        expect={}
        for i,p in enumerate(paths):
            with Session(p,WORKER) as s:
                for b in a:
                    if starts[i]<=b<starts[i]+groups[i]*GROUP_BITS:expect[b]=s.read(b-starts[i])
        before=[sha(p) for p in paths];sides=[pathlib.Path(str(p)+'.pool') for p in paths]
        with GlobalSession(m,WORKER,2) as g:
            assert g.bits==total and g.read_many(a)==[expect[b] for b in a] and g.peak_open==2 and g.opens==4
            reject(lambda:GlobalSession(m,WORKER),(BlockingIOError,))
            for invalid in (-1,total,True,'0'):reject(lambda:g.read(invalid))
            reject(lambda:g.read_many([0,total]));reject(lambda:g.read_many([0]*(MAX_READS+1)))
            raw=[p.read_bytes() for p in sides]
            reject(lambda:g.flip([0,starts[1]]));reject(lambda:g.flip([0,False]));assert raw==[p.read_bytes() for p in sides]
            for i in (3,0,2,1):
                b=starts[i]+63;g.flip([b,b,b]);expect[b]^=1
            assert g.read_many(a)==[expect[b] for b in a];assert len(g.active)<=2
            print(f'mixed tiers: {total} simultaneous bits, {len(a)} ordered reads, 4 atomic shard batches; opens={g.opens}, evictions={g.evictions}, peak_open={g.peak_open} PASS',flush=True)
        with GlobalSession(m,WORKER,1) as g:
            assert g.read_many(a)==[expect[b] for b in a]
            for s in starts:g.flip([s+63]);expect[s+63]^=1
            assert g.read_many(a)==[expect[b] for b in a] and g.peak_open==1
        for i,p in enumerate(paths):
            env=dict(os.environ,V52_UNMUTATED='1');subprocess.run([ENGINE,'scan0',str(shards[i]['first']),str(groups[i]),str(sum(groups)),'3','0',str(modes[i]),str(p)],env=env,check=True,stdout=subprocess.DEVNULL)
        assert [sha(p) for p in paths]==before
        b=starts[1]+64;old=expect[b]
        child=subprocess.run([sys.executable,__file__,'child',str(m),str(b)]);assert child.returncode==91
        with GlobalSession(m,WORKER,2) as g:assert g.read(b)==old^1;assert g.read(b)==old^1;g.flip([b]);assert g.read(b)==old
        with GlobalSession(m,WORKER) as g:assert g.read(b)==old
        invalid=[[],[dict(shards[0],first=1)],[dict(shards[0],groups=3)],[dict(shards[0],groups=True)],[dict(shards[0],path=str(root/'missing'))],[shards[0],dict(shards[0],first=2)]]
        alias=root/'alias';os.link(paths[0],alias);os.link(sides[0],str(alias)+'.pool');invalid.append([shards[0],dict(shards[0],first=2,path=str(alias))])
        for x in invalid:manifest(m,x);reject(lambda:GlobalSession(m,WORKER))
        manifest(m,shards);reject(lambda:GlobalSession(m,WORKER,0));reject(lambda:GlobalSession(m,WORKER,5))
        print('four native full scans, reopen, interruption recovery, 9 malformed manifests/limits, lock and invalid batch rejection PASS',flush=True)
def bench():
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        root=pathlib.Path(d);m=root/'manifest.json';n=64;total=n*4;shards=[]
        for i in range(4):
            p=root/f'b{i}';create(p,i*n,n,total,4);shards.append({'first':i*n,'groups':n,'path':str(p)})
        manifest(m,shards);rng=random.Random(120);a=[i%4*n*GROUP_BITS+rng.randrange(n*GROUP_BITS) for i in range(256)];baseline=None
        for lim in (1,2,4,2,1):
            with GlobalSession(m,WORKER,lim) as g:
                t=time.perf_counter();v=[g.read(b) for b in a];elapsed=time.perf_counter()-t
                if baseline is None:baseline=v
                assert v==baseline
                mem=sum(rss(s.proc.pid) for s in g.active.values());opens=g.opens;evictions=g.evictions
                t=time.perf_counter();v=g.read_many(a);batch=time.perf_counter()-t;assert v==baseline
                print(json.dumps({'logical_bits':total*GROUP_BITS,'limit':lim,'individual_s':elapsed,'grouped_s':batch,'individual_opens':opens,'individual_evictions':evictions,'worker_rss_KiB_end_individual':mem,'peak_open':g.peak_open,'allocated_bytes':sum(os.stat(x['path']).st_blocks*512+os.stat(x['path']+'.pool').st_blocks*512 for x in shards)}),flush=True)
if __name__=='__main__':
    if sys.argv[1:2]==['child']:
        with GlobalSession(sys.argv[2],WORKER) as g:g.flip([int(sys.argv[3])],'pool-rename')
        raise AssertionError('cut missing')
    elif sys.argv[1:]==['bench']:bench()
    else:test()
