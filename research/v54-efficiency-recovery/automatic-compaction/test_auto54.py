import os, pathlib, subprocess, sys, tempfile, time, random, json, hashlib
from auto54 import Store,PoolFull
from global_auto54 import GlobalAuto
from test_packed import init as oldinit, snap, modified, total, WORKER, ENGINE
from session54 import CAP

def init(r,mode=5,profile=3,limit=1<<20,groups=2):
    subprocess.run([ENGINE,'init','0',str(groups),str(groups),str(profile),'0',str(mode),str(r/'base')],check=True,stdout=subprocess.DEVNULL)
    with Store(r,WORKER,limit,mode):pass

def stress():
    with tempfile.TemporaryDirectory(prefix='auto54-',dir='/mnt/data') as d:
        r=pathlib.Path(d);init(r);a=[w*64+(w%64) for w in range(65536)];t=time.monotonic();ops=commits=peak=highwater=0
        with Store(r,WORKER,high=12000,low=6000) as s:
            before=snap(s);basehash=hashlib.sha256((r/'base').read_bytes()).hexdigest()
            for k in range(16):
                for j in range(0,len(a),4096):
                    info=s.flip(a[j:j+4096]);ops+=len(a[j:j+4096]);commits+=info['commits'];peak=max(peak,len(s.pool));highwater=max(highwater,os.fstat(s.afd).st_blocks*512)
                assert snap(s)==(modified(before,a) if k%2==0 else before)
                print('pass',k+1,'ops',ops,'pool',len(s.pool),'arena',os.fstat(s.afd).st_blocks*512,flush=True)
            info=s.service(target=0);commits+=info['commits'];assert not s.pool and not s.mapping and snap(s)==before
            assert os.fstat(s.afd).st_blocks==0 and hashlib.sha256((r/'base').read_bytes()).hexdigest()==basehash
        with Store(r,WORKER) as s: assert snap(s)==before
        print('STRESS PASS',json.dumps(dict(ops=ops,words=len(a),maintenance_commits=commits,peak_pool=peak,arena_highwater=highwater,final_alloc=total(r),elapsed=time.monotonic()-t)),flush=True)

def policy():
    with tempfile.TemporaryDirectory(prefix='auto54-',dir='/mnt/data') as d:
        r=pathlib.Path(d);init(r)
        with Store(r,WORKER,high=8000,low=4000) as s:
            original=snap(s); sparse=[i*32768 for i in range(100)];dense=[w*64 for w in range(100*512,108*512)]
            s.flip(sparse);s.flip(dense);result=s.service(target=100);assert len(s.pool)==100 and set(s.mapping)==set(range(100,108));assert snap(s)==modified(original,sparse+dense)
            print('dense-first avoids 100 sparse low-address groups',result,'pool',len(s.pool),'PASS',flush=True)
    with tempfile.TemporaryDirectory(prefix='auto54-',dir='/mnt/data') as d:
        r=pathlib.Path(d);init(r,limit=8)
        with Store(r,WORKER,high=12000,low=6000) as s:
            before=snap(s);a=[w*64 for w in range(16000)]
            for j in range(0,len(a),4000):s.flip(a[j:j+4000])
            expected=modified(before,a);assert snap(s)==expected
            try:s.flip([16000*64]);raise AssertionError('admitted past cap')
            except PoolFull:pass
            assert snap(s)==expected and len(s.pool)==16000 and not s.mapping
        with Store(r,WORKER) as s:assert snap(s)==expected
        print('full arena rejects new batch without changing logical state PASS',flush=True)
    with tempfile.TemporaryDirectory(prefix='auto54-',dir='/mnt/data') as d:
        r=pathlib.Path(d);init(r)
        with Store(r,WORKER,high=200,low=100,rounds=4) as s:
            a=[i*32768 for i in range(128)];before=snap(s);s.flip(a);info=s.flip([b+64 for b in a]);assert info['forced']>0 and len(s.pool)<=200 and snap(s)==modified(before,a+[b+64 for b in a]);print('sparse pressure fallback',info,'PASS',flush=True)

def child(root,point):
    with Store(root,WORKER,high=6000,low=3000) as s:s.flip([w*64 for w in range(4096,8192)],maintenance_cut=point)

def faults(parent):
    for point in ['redo-write','redo-rename','half-extent','directory-rename','reclaim-sync','unlink']:
        with tempfile.TemporaryDirectory(prefix='auto54-',dir=parent) as d:
            r=pathlib.Path(d);init(r);a=[w*64 for w in range(4096)];b=[w*64 for w in range(4096,8192)]
            with Store(r,WORKER) as s:before=snap(s);s.flip(a)
            p=subprocess.run([sys.executable,__file__,'child',str(r),point]);assert p.returncode==91,(point,p.returncode)
            with Store(r,WORKER) as s:assert snap(s)==modified(before,a);s.flip(b);assert snap(s)==modified(before,a+b)
    print(parent,'6 pressure maintenance process deaths; incoming batch never partially applied PASS',flush=True)

def globaltest():
    with tempfile.TemporaryDirectory(prefix='auto54-',dir='/mnt/data') as d, tempfile.TemporaryDirectory(prefix='auto54-',dir='/dev/shm') as e:
        root=pathlib.Path(d);ram=pathlib.Path(e);dirs=[root/'a',ram/'b',root/'c',ram/'d'];items=[];expected=[];g=0
        for i,r in enumerate(dirs):
            r.mkdir();init(r,mode=3+i%3,profile=i,groups=1);items.append(dict(first=g,groups=1,root=str(r)));g+=1
            with Store(r,WORKER) as s:expected.append(bytearray(snap(s)))
        path=root/'manifest.json';path.write_text(json.dumps(dict(schema=2,shards=items)));G=4194304
        with GlobalAuto(path,WORKER,max_open=1,high=6000,low=3000) as api:
            for k in range(4):
                a=[w*64+1 for w in range(4096)];b=[w*64+1 for w in range(4096,8192)]
                api.flip([k*G+x for x in a]);m=api.flip([k*G+x for x in b]);assert m['commits']>0;expected[k][:]=modified(expected[k],a+b)
            rng=random.Random(9);q=[0,G-1,G,2*G-1,2*G,3*G-1,3*G,4*G-1]+[rng.randrange(4*G) for _ in range(500)];assert api.read_many(q)==[(expected[x//G][(x%G)//8]>>(x%8))&1 for x in q]
            try:api.flip([0,G]);raise AssertionError('cross shard')
            except ValueError:pass
            assert api.peak_open==1
            print('mixed 4 shards',api.bits,'bits,',api.opens,'opens',api.evictions,'evictions, 508 ordered reads PASS',flush=True)
        with GlobalAuto(path,WORKER,max_open=2) as api:assert api.read_many(q)==[(expected[x//G][(x%G)//8]>>(x%8))&1 for x in q]
        for r,v in zip(dirs,expected):
            with Store(r,WORKER) as s:assert snap(s)==v
        bad=root/'bad.json';bad.write_text(json.dumps(dict(schema=2,shards=[items[0],dict(items[0],first=1)])))
        try:GlobalAuto(bad,WORKER);raise AssertionError('alias accepted')
        except ValueError:pass
        print('all four full snapshots after reopen, duplicate backing and cross-shard batch rejection PASS',flush=True)

def randomstress():
    with tempfile.TemporaryDirectory(prefix='auto54-',dir='/mnt/data') as d:
        r=pathlib.Path(d);init(r,limit=2<<20,groups=4);rng=random.Random(54);t=time.monotonic()
        with Store(r,WORKER,high=12000,low=6000) as s:
            original=snap(s);expected=bytearray(original);start=total(r);peak=forced=commits=0
            batches=int(os.getenv('RANDOM_BATCHES','8'))
            for j in range(batches):
                a=[rng.randrange(s.bits) for _ in range(4096)];info=s.flip(a);forced+=info['forced'];commits+=info['commits'];peak=max(peak,len(s.pool))
                for b in a:expected[b//8]^=1<<(b%8)
                if j%8==7:assert snap(s)==expected
            print('RANDOM PASS',json.dumps(dict(ops=batches*4096,bits=s.bits,commits=commits,forced_rounds=forced,peak_pool=peak,final_pool=len(s.pool),active_extents=len(s.mapping),initial_alloc=start,final_alloc=total(r),arena_alloc=os.fstat(s.afd).st_blocks*512,elapsed=time.monotonic()-t)),flush=True)
        with Store(r,WORKER) as s:assert snap(s)==expected

if __name__=='__main__':globals()[sys.argv[1]](*sys.argv[2:])
