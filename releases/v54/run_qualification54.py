"""Sequential, resumable qualification; only explicit fresh disposable scratch.
Build with make all. Never resumes partially written stores. Resume skips only
completed cases with exact source/binary/command/env and log digest matches.
Resource peaks sampled, cgroup shared; no resetting host counters or quotas.
"""
import argparse, fcntl, hashlib, json, os, pathlib, signal, subprocess, sys, tempfile, time
from monitor54 import avail,events,mem,tree
from tier54 import fs_budget
ROOT=pathlib.Path(__file__).resolve().parent
M=1<<20; LIMIT=int(pathlib.Path('/sys/fs/cgroup/memory.max').read_text())
SEED=15111065706836454659
BIN=('staged53','staged54','reloc54','invert54','verify54','plan54','replay54.so')
CASES={
 'smoke': [('native-smoke', 'qualify_native54.py', 8,0,5),('global-smoke','qualify_global54.py',2,0,4)],
 'matched': [('native-'+str(s)+'-'+str(m),'qualify_native54.py',1152,s,m) for s in (0,SEED) for m in (3,4,5)]+[('global-'+str(s)+'-'+str(m),'qualify_global54.py',288,s,m) for s in (0,SEED) for m in (4,5)]}
def sha(p):
 h=hashlib.sha256()
 with open(p,'rb') as f:
  for block in iter(lambda:f.read(1<<20),b''):h.update(block)
 return h.hexdigest()
def canonical(x):return json.dumps(x,sort_keys=True,separators=(',',':')).encode()
def atomic(p,x):
 with tempfile.NamedTemporaryFile(dir=p.parent,delete=False) as f:
  q=pathlib.Path(f.name);f.write(canonical(x)+b'\n');f.flush();os.fsync(f.fileno())
 os.replace(q,p);fd=os.open(p.parent,os.O_DIRECTORY);os.fsync(fd);os.close(fd)
def inputs():
 files=[ROOT/'Makefile',ROOT/'.build-config',*ROOT.glob('*.py'),*ROOT.glob('src/*.[ch]'),*ROOT.glob('v53/src/*.[ch]'),*(ROOT/b for b in BIN)]
 return {str(p.relative_to(ROOT)):sha(p) for p in sorted(set(files))}
def cleanenv():
 # Explicit environment allowlist avoids inherited engine knobs, credentials,
 # accidental Python overlays, shell noise and spurious cache invalidation.
 e={k:os.environ[k] for k in ('PATH','CC','CFLAGS','V54_FLAGS','COMMON','LDLIBS') if k in os.environ}
 e.update(LC_ALL='C',LANG='C',PYTHONHASHSEED='0')
 return e

def safe(c=None,d=None,r=None):
 df,da=fs_budget('/mnt/data');rf,ra=fs_budget('/dev/shm')
 return (mem() if c is None else c)<=LIMIT-512*M and (da if d is None else d)>=df and (ra if r is None else r)>=rf
def stop(p):
 try:os.killpg(p.pid,signal.SIGTERM)
 except ProcessLookupError:pass
 try:p.wait(timeout=2)
 except subprocess.TimeoutExpired:pass
 try:os.killpg(p.pid,signal.SIGKILL)
 except ProcessLookupError:pass
 p.wait()
def run(out,case,identity,env,timeout):
 name,script,*args=case;log=out/(name+'.log');state=out/(name+'.json')
 cmd=[sys.executable,str(ROOT/script),*map(str,args)]
 key=hashlib.sha256(canonical([identity,cmd,timeout])).hexdigest()
 try:
  old=json.loads(state.read_text())
  if old['key']==key and old['status']=='pass' and sha(log)==old['log_sha256']:
   print('SKIP verified',name,flush=True);return old
 except (OSError,ValueError,KeyError):pass
 if not safe():raise RuntimeError('resource guard before '+name)
 # Failed attempts retained; never silently overwrite previous evidence.
 if log.exists():log.rename(out/(name+'.previous-'+str(time.time_ns())+'.log'))
 if state.exists():state.rename(out/(name+'.previous-'+str(time.time_ns())+'.json'))
 with tempfile.TemporaryDirectory(prefix='bse54-test-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='bse54-test-',dir='/dev/shm') as r:
  childenv=dict(env,BSE_TEST_DISK=d,BSE_TEST_RAM=r);start=mem();peak=start;df=avail('/mnt/data');rf=avail('/dev/shm');dm=df;rm=rf;rss=largest=samples=0;ev=events();t=time.monotonic();reason=''
  with log.open('wb') as f:
   p=subprocess.Popen(cmd,cwd=ROOT,env=childenv,stdout=f,stderr=subprocess.STDOUT,start_new_session=True)
   try:
    while True:
     c=mem();dnow=avail('/mnt/data');rnow=avail('/dev/shm');peak=max(peak,c);dm=min(dm,dnow);rm=min(rm,rnow);a,b=tree(p.pid);rss=max(rss,a);largest=max(largest,b);samples+=1
     if p.poll() is not None:break
     if time.monotonic()-t>timeout:reason='timeout';stop(p);break
     if not safe(c,dnow,rnow):reason='resource guard';stop(p);break
     time.sleep(.05)
   finally:
    if p.poll() is None:stop(p)
   f.flush();os.fsync(f.fileno())
  delta={k:v-ev.get(k,0) for k,v in events().items()}; lines=log.read_text(errors='replace').splitlines();prefix='UNIFIED PASS ' if 'global' in script else 'QUAL PASS ';results=[json.loads(l[len(prefix):]) for l in lines if l.startswith(prefix)]
  passed=p.returncode==0 and not reason and len(results)==1 and not any(delta.get(k,0) for k in ('max','oom','oom_kill','oom_group_kill'))
  result=dict(name=name,key=key,status='pass' if passed else 'fail',reason=reason,exit=p.returncode,seconds=time.monotonic()-t,interval_s=.05,samples=samples,cgroup_start=start,cgroup_peak_sampled=peak,process_tree_rss_peak_sampled=rss,largest_process_rss_peak_sampled=largest,disk_free_start=df,disk_free_min_sampled=dm,tmpfs_free_start=rf,tmpfs_free_min_sampled=rm,memory_events_delta=delta,result=results[0] if len(results)==1 else None,log_sha256=sha(log))
 # Scratch cleanup completed before status publication.
 result.update(disk_free_end=avail('/mnt/data'),tmpfs_free_end=avail('/dev/shm'),cgroup_end=mem());atomic(state,result);print(json.dumps(result),flush=True)
 return result

def main():
 ap=argparse.ArgumentParser();ap.add_argument('suite',choices=CASES);ap.add_argument('--out',type=pathlib.Path,default=ROOT/'qualification'/'runner');ap.add_argument('--timeout',type=float,default=40);ap.add_argument('--only');a=ap.parse_args();assert 0<a.timeout<=600
 out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
 with (ROOT/'.qualification-lock').open('a') as project_lock, (out/'lock').open('a') as lock:
  fcntl.flock(project_lock,fcntl.LOCK_EX|fcntl.LOCK_NB);fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
  env=cleanenv();subprocess.run(['make','-s','-j2','all'],cwd=ROOT,env=env,check=True)
  manifest=dict(files=inputs(),environment_sha256=hashlib.sha256(canonical(env)).hexdigest(),python=sys.version,kernel=os.uname().release,memory_limit=LIMIT)
  identity=hashlib.sha256(canonical(manifest)).hexdigest();atomic(out/('inputs-'+identity+'.json'),manifest)
  cases=[c for c in CASES[a.suite] if not a.only or c[0]==a.only]
  if not cases:raise ValueError('no matching cases')
  for c in cases:
   if run(out,c,identity,env,a.timeout)['status']!='pass':return 1
 return 0
if __name__=='__main__':sys.exit(main())
