"""Guarded staged Q32 qualification, with immutable plan and per-stage evidence.
Run setup once; next executes one foreground monitored stage. No auto-retry of
uncertain initializations/mutations; inversion and preflight are bounded/reopenable.
The test payload is separate from evidence and never bundled with source.
"""
import collections, csv, fcntl, glob, hashlib, json, os, pathlib, re, subprocess, sys, time
from auto54 import Store
from global_auto54 import GlobalAuto
from global_invert54 import GlobalInversion
from session54 import atomic, encode_pool
from reserve54 import provision, NAME
from test_resource54 import anchors
from qualify_global54 import HERE,G,mix,stage
from monitor54 import mem,avail,events
from tier54 import DISK_FLOOR,TMPFS_FLOOR,MEMORY_FLOOR
from guarded_monitor54 import run
M=1<<20
WORKER=HERE/'reloc54'; PLANNER=HERE/'invert54'
CODE=sorted([*HERE.glob('*.py'),*HERE.glob('src/*.c'),*HERE.glob('src/*.h'),HERE/'Makefile',*[HERE/p for p in ('staged54','verify54','reloc54','invert54','replay54.so','span55.so','replay55.so')]])

def sha(p):return hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
def write(p,obj):atomic(p,json.dumps(obj,sort_keys=True).encode())
def read(p):return json.loads(p.read_text())
def fingerprint():return {str(p.relative_to(HERE)):sha(p) for p in CODE}
def eventcheck(before):
    now=events();assert all(now[k]==before[k] for k in ('max','oom','oom_kill','oom_group_kill'))

class Run:
    def __init__(self, name):
        if not re.fullmatch(r'v55-q32-(?:750|740|smoke)-[a-z0-9-]{1,40}',name):raise ValueError('run name')
        self.name=name;self.e=pathlib.Path('/mnt/data')/(name+'-evidence');self.d=pathlib.Path('/mnt/data')/(name+'-payload');self.r=pathlib.Path('/dev/shm')/(name+'-payload');self.man=self.d/'manifest.json'
    def setup(self,planfile,smoke=False):
        assert not any(x.exists() for x in (self.e,self.d,self.r))
        source=read(pathlib.Path(planfile));target=740_000_000_000 if '-740-' in self.name else 750_000_000_000
        for p,h in source['source_files'].items():assert sha(HERE/p)==h
        p=next(p for p in source['plans'] if p['target']==target and p['mode']==7)
        assert p['modeled_go'] and p['mode']==7 and p['policy']=='unified-tier-aware'
        assert p['disk_margin']>=256*M and p['tmpfs_margin']>=0 and p['cgroup_margin']>=0
        # Recompute admission against current snapshot, not a historical GO.
        assert avail('/mnt/data')>=source['disk_available']-p['disk_margin']+256*M
        assert avail('/dev/shm')>=source['tmpfs_available']-p['tmpfs_margin']
        assert mem()<source['operating_assumption'] and int(pathlib.Path('/sys/fs/cgroup/memory.max').read_text())==source['memory_limit']
        if smoke:
            rows=[tuple(map(int,x)) for fn in sorted(HERE.glob('../sizing/range-*.csv')) for x in csv.reader(fn.open())]
            shards=[];first=0
            for n,t in ((2,'disk'),(2,'disk'),(2,'ram'),(2,'ram')):
                base=32+sum(x[3]+1024 for x in rows[first:first+n]);shards.append(dict(first=first,groups=n,tier=t,bits=n*G,base_length=base,base_rounded=(base+4095)//4096*4096));first+=n
            p=dict(p,bits=first*G,groups=first,shards=shards,target=0)
        else:assert len(p['shards'])==23
        self.e.mkdir();self.d.mkdir();self.r.mkdir()
        items=[dict(first=s['first'],groups=s['groups'],root=str((self.d if s['tier']=='disk' else self.r)/f'shard-{i:02d}')) for i,s in enumerate(p['shards'])]
        manifest=dict(schema=2,shards=items);write(self.man,manifest)
        write(self.e/'plan.json',dict(plan=p,source_sha=sha(planfile),code=fingerprint(),events=events(),manifest=manifest,manifest_sha=sha(self.man),disk_id=list((self.d.stat().st_dev,self.d.stat().st_ino)),ram_id=list((self.r.stat().st_dev,self.r.stat().st_ino)),smoke=smoke))
        print('SETUP',p['bits'],len(items),'shards',flush=True)
    def load(self):
        self.cfg=read(self.e/'plan.json');self.p=self.cfg['plan'];self.items=self.cfg['manifest']['shards'];self.roots=[pathlib.Path(s['root']) for s in self.items];self.total=self.p['groups'];self.bits=self.p['bits'];self.n=len(self.items)
        assert sha(self.man)==self.cfg['manifest_sha'] and read(self.man)==self.cfg['manifest'] and fingerprint()==self.cfg['code']
        assert [self.d.stat().st_dev,self.d.stat().st_ino]==self.cfg['disk_id'] and [self.r.stat().st_dev,self.r.stat().st_ino]==self.cfg['ram_id']
        eventcheck(self.cfg['events'])
        self.flips=[mix(j+12354789)%self.bits for j in range(4000)];self.flips[:5]=[0,self.bits-1,G-1,G,mix(5+12354789)%self.bits];self.reads=self.flips+[mix(j+0xF5ED2E3)%self.bits for j in range(4096)];self.parity=collections.Counter(self.flips)
    def batch(self,i):
        s=self.items[i];return [b for b in self.flips if s['first']*G<=b<(s['first']+s['groups'])*G]
    def receipt(self,key):return self.e/(key+'.receipt.json')
    def done(self,key):
        p=self.receipt(key)
        if not p.exists():return False
        a=read(p);assert a['log_sha']==sha(self.e/(key+'.log')) and a['key']==key and a['resource']['exit']==0 and not a['resource']['reason'];return True
    def stagecmd(self,key):
        # A started marker without receipt is never silently replayed. Read-only
        # scans could be manually retried after inspection; no automatic guessing.
        assert not (self.e/(key+'.started')).exists() and not self.done(key)
        write(self.e/(key+'.started'),dict(key=key,ts=time.time()))
        rc=run(str(self.e/(key+'.log')),[sys.executable,str(pathlib.Path(__file__).resolve()),self.name,'execute',key],timeout=90)
        if rc:raise RuntimeError('stage did not pass: '+key)
        log=(self.e/(key+'.log')).read_text();assert 'RUN STAGE PASS '+key+'\n' in log
        r=json.loads(log.split('RESOURCE ')[-1]);eventcheck(self.cfg['events']);write(self.receipt(key),dict(key=key,log_sha=sha(self.e/(key+'.log')),resource=r))
        if key=='finish':
            result=read(self.e/'result.json');result.update(peak_cgroup=max(result['peak_cgroup'],r['cgroup_peak_sampled']),peak_rss=max(result['peak_rss'],r['process_tree_rss_peak_sampled']),min_disk=min(result['min_disk'],r['disk_free_min_sampled']),min_tmpfs=min(result['min_tmpfs'],r['tmpfs_free_min_sampled']),summed_seconds=result['summed_seconds']+r['seconds']);write(self.e/'result.json',result)
    def next_key(self):
        keys=[*[f'init-{i:02d}' for i in range(self.n)],'mutate',*[f'scan0-{i:02d}' for i in range(self.n)],'start',*[f'preflight-{i:02d}' for i in range(self.n)]]
        for k in keys:
            if not self.done(k):return k
        j=0
        while self.done(f'invert-{j:03d}'):j+=1
        if not (self.e/'inverted.json').exists():return f'invert-{j:03d}'
        assert j>0 and read(self.e/f'invert-{j-1:03d}.json')==read(self.e/'inverted.json') and read(self.e/'inverted.json')['done']
        assert not pathlib.Path(str(self.man)+'.inversion').exists()
        for k in [*[f'scan1-{i:02d}' for i in range(self.n)],'finish']:
            if not self.done(k):return k
        return None
    def execute(self,key):
        assert (self.e/(key+'.started')).exists() and not self.receipt(key).exists()
        if key.startswith('init-'):
            i=int(key.split('-')[1]);s=self.p['shards'][i];r=self.roots[i];r.mkdir(exist_ok=False)
            bound=s['base_rounded']+M
            if s['tier']=='ram':assert avail('/dev/shm')>bound+TMPFS_FLOOR+128*M+64*M and mem()+bound+MEMORY_FLOOR+256*M<self.cfg['plan'].get('memory_limit',4294967296)
            else:assert avail('/mnt/data')>bound+DISK_FLOOR+128*M+64*M
            t=stage('staged54','init',r,s['first'],s['groups'],self.total,0,7)
            with Store(r,WORKER,M,7):pass
            a=(r/'base').stat();assert a.st_size==s['base_length'] and s['base_rounded']<=a.st_blocks*512<=bound
            write(self.e/(key+'.json'),dict(length=a.st_size,allocation=a.st_blocks*512,dev=a.st_dev,ino=a.st_ino,seconds=t))
        elif key=='mutate':
            with GlobalAuto(self.man,WORKER,max_open=1) as x:
                before=x.read_many(self.reads)
                for i in range(self.n):
                    assert not x._session(i).pool
                    if self.batch(i):x.flip(self.batch(i))
                after=x.read_many(self.reads);assert after==[v^(self.parity[b]&1) for b,v in zip(self.reads,before)]
            write(self.e/'mutated.json',dict(values=after,requests=len(self.flips),distinct_words=len({b//64 for b in self.flips})))
        elif key.startswith(('scan0-','scan1-')):
            phase,si=key.split('-');i=int(si);s=self.items[i];r=self.roots[i]
            with GlobalAuto(self.man,WORKER,max_open=1) as x:
                local=x._session(i);assert not local.mapping and len(local.pool)==len({b//64 for b in self.batch(i)})
                p=r/'verify.pool';assert not p.exists();p.write_bytes(encode_pool(local.pool,local.bits//64))
                try:stage('verify54',phase,r,s['first'],s['groups'],self.total,0,7,p)
                finally:p.unlink()
        elif key=='start':
            os.environ['INV_RESERVE']='shared'
            for r in anchors(self.roots):provision(r)
            with GlobalInversion(self.man,PLANNER,WORKER,frames=2048) as x:x.start_staged()
        elif key.startswith('preflight-'):
            os.environ['INV_RESERVE']='shared';i=int(key.split('-')[1])
            with GlobalInversion(self.man,PLANNER,WORKER,frames=2048) as x:
                s=x.state();assert s['phase']=='preflight' and s['cursor']==i
                done=x.preflight_step(1);assert done==(i==self.n-1)
        elif key.startswith('invert-'):
            os.environ['INV_RESERVE']='shared'
            with GlobalInversion(self.man,PLANNER,WORKER,frames=2048) as x:
                assert x.statepath.exists();done=x.run(max_chunks=128);stats=dict(done=done,chunks=x.chunks,peak_journal=x.maxjournal,journal_total=x.journal_total,cursor=None if done else x.state()['cursor'])
            write(self.e/(key+'.json'),stats)
            if done:write(self.e/'inverted.json',stats)
            print('INVERSION',json.dumps(stats),flush=True)
        elif key=='finish':
            with GlobalAuto(self.man,WORKER,max_open=1) as x:assert x.read_many(self.reads)==[v^1 for v in read(self.e/'mutated.json')['values']]
            alloc=[]
            for i,r in enumerate(self.roots):
                a=(r/'base').stat();old=read(self.e/f'init-{i:02d}.json');assert (a.st_size,a.st_blocks*512,a.st_dev,a.st_ino)==(old['length'],old['allocation'],old['dev'],old['ino']);alloc.append(a.st_blocks*512)
            # Exact sample counts from every independent scan.
            counts={}
            for phase in ('scan0','scan1'):
                records=[re.search(r'flips=(\d+) reads=(\d+) random=(\d+)',(self.e/f'{phase}-{i:02d}.log').read_text()).groups() for i in range(self.n)]
                counts[phase]=[sum(int(a[j]) for a in records) for j in range(3)];assert counts[phase]==[4000,48000,4096]
                verified=[re.search(r'verify inv=\d+ .*?errors=0 read_errors=0 flips=(\d+) reads=(\d+)',(self.e/f'{phase}-{i:02d}.log').read_text()).groups() for i in range(self.n)]
                assert sum(int(a[0]) for a in verified)==4000 and sum(int(a[1]) for a in verified)==52000
            rs=[read(p)['resource'] for p in self.e.glob('*.receipt.json')];steps=[read(p) for p in self.e.glob('invert-*.json') if not p.name.endswith('.receipt.json')]
            out=dict(status='verified',bits=self.bits,mode=7,seed=0,shards=self.n,base_alloc=sum(alloc),disk_base=sum(a for a,s in zip(alloc,self.p['shards']) if s['tier']=='disk'),ram_base=sum(a for a,s in zip(alloc,self.p['shards']) if s['tier']=='ram'),all_alloc=sum(p.stat().st_blocks*512 for root in (self.d,self.r) for p in root.rglob('*') if p.is_file()),reserved=sum((r/NAME).stat().st_blocks*512 for r in anchors(self.roots)),requests=4000,distinct_words=len({b//64 for b in self.flips}),api_reads_per_pass=len(self.reads),native_counts=counts,full_scans=2*self.n,commits=sum(s['chunks'] for s in steps),journal_total=sum(s['journal_total'] for s in steps),peak_journal=max(s['peak_journal'] for s in steps),peak_cgroup=max(s['cgroup_peak_sampled'] for s in rs),peak_rss=max(s['process_tree_rss_peak_sampled'] for s in rs),min_disk=min(s['disk_free_min_sampled'] for s in rs),min_tmpfs=min(s['tmpfs_free_min_sampled'] for s in rs),summed_seconds=sum(s['seconds'] for s in rs),events=events())
            write(self.e/'result.json',out);print('QUALIFICATION',json.dumps(out),flush=True)
        else:raise ValueError(key)
        print('RUN STAGE PASS '+key,flush=True)
    def status(self):
        receipts=list(self.e.glob('*.receipt.json'));init=[read(p) for p in self.e.glob('init-*.json') if not p.name.endswith('.receipt.json')];r=[read(p)['resource'] for p in receipts];print(json.dumps(dict(next=self.next_key(),receipts=len(receipts),initialized=len(init),base_alloc=sum(a['allocation'] for a in init),disk_free=avail('/mnt/data'),tmpfs_free=avail('/dev/shm'),cgroup=mem(),peak_sampled=max([mem()]+[a['cgroup_peak_sampled'] for a in r]),result=(read(self.e/'result.json') if self.done('finish') else None)),indent=2))

if __name__=='__main__':
    os.environ.update(INV_PATCH='1',INV_PATCH_NATIVE='1',INV_PATCH_DECODE_NATIVE='1',INV_NATIVE_REPLAY='1',BSE_INVERT_WORKERS='4')
    x=Run(sys.argv[1]);cmd=sys.argv[2]
    if cmd=='setup':x.setup(sys.argv[3],smoke='-smoke-' in x.name)
    else:
        x.load()
        if cmd=='execute':x.execute(sys.argv[3])
        elif cmd=='status':x.status()
        elif cmd=='next':
            with (x.e/'runner.lock').open('a') as f:
                fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB)
                for _ in range(int(sys.argv[3]) if len(sys.argv)>3 else 1):
                    key=x.next_key()
                    if key is None:break
                    x.stagecmd(key)
            x.status()
        else:raise ValueError(cmd)
