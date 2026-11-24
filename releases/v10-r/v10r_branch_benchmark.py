"""V10-R research prototype: exact scenario counts with sparse deltas.
Not integrated into the V9 storage engine. No persistence or crash consistency.
Compares dense bitmap clone+count, precomputed sparse corrections, and page COW
payload sizes. All methods share the same baseline and changes.
"""
import numpy as np, time, json, statistics
N=1<<27; B=N//8; PAGE=4096; BRANCHES=24
rng=np.random.default_rng(20261124)
# Three independent flags, each random-looking. Eligibility A & B & ~C.
a,b,c=(rng.integers(0,256,size=B,dtype=np.uint8) for _ in range(3))
def count(x): return int(np.bitwise_count(x).sum(dtype=np.uint64))
t=time.perf_counter(); gate=a&b; eligible=gate&~c; base=count(eligible); setup=time.perf_counter()-t
print(json.dumps({'type':'setup','universe':N,'bytes_per_plane':B,'base_count':base,'setup_s':setup,'branches':BRANCHES,'numpy':np.__version__}),flush=True)
def readbits(buf,ids): return (buf[ids>>3]>>(ids&7))&1
for pattern,k in [('uniform',64),('uniform',4096),('clustered',4096),('uniform',262144),('uniform',4194304)]:
    times={'dense':[],'delta':[]}; pages=[]; sparse=[]; changed=[]; counts=[]
    for j in range(BRANCHES if k<1000000 else 4):
        if pattern=='clustered':
            start=int(rng.integers(0,N-65536)); ids=rng.choice(65536,k,replace=False,shuffle=False).astype(np.uint32)+start
        else: ids=rng.choice(N,k,replace=False,shuffle=False).astype(np.uint32)
        ids.sort()
        # Branch changes toggle the C flag. Only A&B states can affect result.
        # Both methods operate on the same precomputed eligibility and gate.
        t=time.perf_counter(); eff=ids[readbits(gate,ids)!=0]; old=readbits(eligible,eff); answer=base+len(eff)-2*int(old.sum(dtype=np.uint64)); times['delta'].append(time.perf_counter()-t)
        t=time.perf_counter(); eff2=ids[readbits(gate,ids)!=0]; dense=eligible.copy(); np.bitwise_xor.at(dense,eff2>>3,(1<<(eff2&7)).astype(np.uint8)); answer2=count(dense); times['dense'].append(time.perf_counter()-t)
        # Independent full recomputation from original flags verifies the actual scenario.
        c2=c.copy();np.bitwise_xor.at(c2,ids>>3,(1<<(ids&7)).astype(np.uint8)); ref=gate&~c2
        assert answer==answer2==count(ref) and np.array_equal(dense,ref)
        assert np.array_equal(readbits(c2,ids),1-readbits(c,ids))
        pages.append(len(np.unique(ids//(PAGE*8)))*PAGE);sparse.append(ids.nbytes);changed.append(len(eff));counts.append(answer)
    d=statistics.median(times['dense']);s=statistics.median(times['delta'])
    print(json.dumps({'type':'test','pattern':pattern,'flips':k,'branches':len(counts),'dense_median_s':d,'delta_median_s':s,'speedup':d/s,'dense_branch_bytes':B,'sparse_delta_bytes':int(statistics.median(sparse)),'cow_page_payload_bytes':int(statistics.median(pages)),'effective_flips_median':statistics.median(changed),'verified':len(counts),'errors':0}),flush=True)
