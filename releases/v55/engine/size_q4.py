"""Bounded exact sizing batches. Output is published only after independent
G11-row equality, contiguous coverage and successful guarded subprocess."""
import csv, glob, pathlib, subprocess, sys, hashlib, json
from session54 import atomic
E=pathlib.Path('q4-evidence'); STEP=12000; N=170470
old=[tuple(map(int,r)) for p in sorted(glob.glob('qualification/range-*.csv')) for r in csv.reader(open(p))]
assert len(old)==N and all(r[0]==i and r[4]==128 for i,r in enumerate(old))
def valid(p,first,n):
    rows=[tuple(map(int,r)) for r in csv.reader(p.open())]
    assert len(rows)==n and all(len(r)==5 and r[0]==i and r[1]==old[i][2] and r[2]<=r[1] and r[3:]==(128,128) for i,r in enumerate(rows,first))
    return rows
for first in map(int,sys.argv[1:]):
    assert 0<=first<N and first%STEP==0
    n=min(STEP,N-first);p=E/f'q4-range-{first:06}.csv';log=p.with_suffix('.log');marker=p.with_suffix('.json')
    def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
    key=dict(plan=digest(pathlib.Path('planq4')),first=first,groups=n)
    try:resume=p.exists() and log.exists() and marker.exists() and json.loads(marker.read_text())==dict(key,csv=digest(p),log=digest(log))
    except (ValueError,OSError):resume=False
    if resume:
        valid(p,first,n);print('RESUME VERIFIED',first);continue
    tmp=p.with_suffix('.tmp');subprocess.run([sys.executable,'guarded_monitor54.py',str(log),'bash','-c',f'./planq4 {first} {n} 3 0 4 > {tmp}'],check=True)
    rows=valid(tmp,first,n);tmp.replace(p);atomic(marker,json.dumps(dict(key,csv=digest(p),log=digest(log))).encode())
    print('EXACT PASS',first,n,sum(r[1]-r[2] for r in rows),flush=True)
