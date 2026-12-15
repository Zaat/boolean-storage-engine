"""Resumable exact per-group accounting; preserve validated rows and hashes."""
import csv,hashlib,json,pathlib,sys
from guarded_monitor54 import run
N=180000; STEP=12000; root=pathlib.Path('../sizing'); root.mkdir(exist_ok=True)
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def valid(p,a,n):
 rows=[tuple(map(int,r)) for r in csv.reader(p.open())]
 assert len(rows)==n and all(len(r)==7 and r[0]==i and 0<r[3]<=r[2]<=r[1] and r[4:]==(128,128,128) for i,r in enumerate(rows,a))
 return rows
for a in map(int,sys.argv[1:]):
 assert a%STEP==0 and 0<=a<N
 n=min(STEP,N-a); p=root/f'range-{a:06}.csv'; log=p.with_suffix('.log'); mark=p.with_suffix('.json'); tmp=p.with_suffix('.tmp'); key=dict(binary=digest(pathlib.Path('planwide55')),first=a,groups=n,seed=0)
 if p.exists() and log.exists() and mark.exists() and json.loads(mark.read_text())==dict(key,csv=digest(p),log=digest(log)):
  valid(p,a,n);continue
 rc=run(str(log),['bash','-c',f'./planwide55 {a} {n} 0 4 > {tmp}'],timeout=90)
 if rc:raise SystemExit(rc)
 rows=valid(tmp,a,n);tmp.replace(p);mark.write_text(json.dumps(dict(key,csv=digest(p),log=digest(log))));print('EXACT',a,n,sum(r[1] for r in rows),sum(r[3] for r in rows),flush=True)
