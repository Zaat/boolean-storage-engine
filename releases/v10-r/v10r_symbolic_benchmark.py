"""Exact count of budget-feasible subsets, with explicitly stored excluded IDs.
This demonstrates an established dynamic programming technique plus sparse exceptions;
not a new general SAT solver, and not integrated into V9.
"""
import numpy as np, time, json
rng=np.random.default_rng(4321); n=38; U=1<<n; budget=600; cap=16
w=rng.integers(8,81,size=n,dtype=np.int64)
# Generate counts with integer weights; exact uint64 is safe since all counts <= 2**38.
t=time.perf_counter(); dp=np.zeros((cap+1,budget+1),dtype=np.uint64);dp[0,0]=1
for x in w: dp[1:,x:]+=dp[:-1,:-x].copy()
count=int(dp.sum()); dp_t=time.perf_counter()-t
# Independent meet-in-the-middle baseline, grouped by cardinality.
t=time.perf_counter()
def half(ws):
    sums=np.zeros(1,dtype=np.int32); ks=np.zeros(1,dtype=np.int8)
    for x in ws: sums=np.concatenate((sums,sums+x));ks=np.concatenate((ks,ks+1))
    return sums,ks
l,lk=half(w[:n//2]);r,rk=half(w[n//2:]); total=0
for i in range(cap+1):
    ls=l[lk==i];rs=np.sort(r[rk<=cap-i]);total+=int(np.searchsorted(rs,budget-ls,side='right').sum(dtype=np.int64))
mitm_t=time.perf_counter()-t;assert count==total
# Explicitly exclude a deterministic list of arbitrary already-inspected IDs.
# A state ID uses the original 38 decisions; exact eligibility is evaluated only for IDs present.
ids=np.unique(rng.integers(0,U,size=100000,dtype=np.uint64));t=time.perf_counter()
sums=np.zeros(len(ids),dtype=np.int32)
for j,x in enumerate(w): sums+=(((ids>>j)&1)*x).astype(np.int32)
valid=(sums<=budget)&(np.bitwise_count(ids)<=cap);removed=int(valid.sum());remaining=count-removed;ex_t=time.perf_counter()-t
# Independent scalar check of every exception.
ref=sum(1 for raw in ids if (i:=int(raw)).bit_count()<=cap and sum(int(x) for j,x in enumerate(w) if (i>>j)&1)<=budget)
assert ref==removed
print(json.dumps(dict(variables=n,universe=U,budget=budget,max_selected=cap,weights=w.tolist(),eligible=count,dp_s=dp_t,dp_table_bytes=dp.nbytes,mitm_s=mitm_t,mitm_array_bytes=l.nbytes+lk.nbytes+r.nbytes+rk.nbytes,excluded_ids=len(ids),excluded_payload_bytes=ids.nbytes,eligible_excluded=removed,remaining=remaining,exception_eval_s=ex_t,errors=0)),flush=True)
