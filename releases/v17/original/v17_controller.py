"""Controller for explicitly provisioned local helpers. Remote resource identity must
be assigned by operator; cgroup paths alone are not unique across hosts.
"""
from v17_compressed import *

def rebalance_local(helpers,cap_bytes,reserve=128*1024**2):
    """Shared local budget; never sum available memory reported by same cgroup.
    Evict before growing. Cache payload budget only, not a hard RSS guarantee.
    """
    stats=[json.loads(h.call(INFO)) for h in helpers]
    comp=[(h,s) for h,s in zip(helpers,stats) if 'cache_capacity' in s]
    if not comp:return dict(helpers=stats,assigned=0)
    r=resources('/mnt/data');current=r['memory_current'];limit=r['memory_limit']
    resident=sum(s['cache_resident'] for _,s in comp)
    allowed=cap_bytes if limit is None or current is None else min(cap_bytes,max(0,limit-current-reserve+resident))
    target=min(128*1024**2,max(PAGE,(allowed//len(comp)//PAGE)*PAGE))
    if allowed<len(comp)*PAGE:raise MemoryError('budget below minimum one page per compressed helper')
    for h,s in comp:
        if s['cache_capacity']>target:h.call(RESIZE,U64.pack(target))
    for h,s in comp:
        if s['cache_capacity']<target:h.call(RESIZE,U64.pack(target))
    return dict(shared_limit=limit,observed_current=current,assigned=target*len(comp),per_helper=target,helpers=[json.loads(h.call(INFO)) for h in helpers])

def test():
    rng=random.Random(1700);sizes=[4*1024**2,8*1024**2,4*1024**2];n=sum(sizes);ref=bytearray(rng.randbytes(n));
    with tempfile.TemporaryDirectory(prefix='v17_mixed_',dir='/mnt/data') as d:
        def launch(create):
            hs=[]
            for i,z in enumerate(sizes):
                path=str(Path(d)/f'shard{i}');raw=i==1
                cmd=[sys.executable,str(Path(__file__).with_name('v16_shards.py')),'serve',path,str(z)] if raw else [sys.executable,str(Path(__file__).with_name('v17_compressed.py')),path,str(z),'--cache-mib','2']
                hs.append(Helper(cmd+(['--create'] if create else []),z))
            return hs
        hs=launch(True);s=Shards(hs);off=0
        for h,z in zip(hs,sizes):
            for j in range(0,z,1024**2):h.call(PUT,U64.pack(j)+ref[off+j:off+j+1024**2])
            off+=z
        ix=[rng.randrange(n*8) for _ in range(25000)];ix[:6]=[0,sizes[0]*8-1,sizes[0]*8,sum(sizes[:2])*8-1,sum(sizes[:2])*8,n*8-1]
        assert s.route(GET,ix)==bytes((ref[a//8]>>(a%8))&1 for a in ix)
        s.route(FLIP,ix)
        for a in ix:ref[a//8]^=1<<(a%8)
        low=rebalance_local(hs,2*PAGE)
        assert low['assigned']==2*PAGE
        assert sum(x.get('cache_resident',0) for x in low['helpers'])<=2*PAGE
        high=rebalance_local(hs,4*1024**2);assert high['assigned']==4*1024**2
        assert s.route(GET,ix)==bytes((ref[a//8]>>(a%8))&1 for a in ix)
        s.close();hs=launch(False);s=Shards(hs);actual=bytearray()
        for h,z in zip(hs,sizes):
            for j in range(0,z,1024**2):actual.extend(h.call(READ,struct.pack('<QQ',j,1024**2)))
        assert actual==ref;s.close()
        print(json.dumps(dict(bits=n*8,raw_shards=1,compressed_shards=2,reads=50000,writes=25000,low=low,high=high,errors=0,reopen_verified=True)))
if __name__=='__main__':test()
