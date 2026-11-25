import os,sys,tempfile,subprocess,shutil,fcntl,hashlib
from pathlib import Path
from migrate53 import load,save
root=Path(__file__).parent
with tempfile.TemporaryDirectory(prefix='v53-fault-',dir='/mnt/data') as d:
    base=Path(d)/'original';env=dict(os.environ,V49_WORKERS='2');groups='2'
    def run(cmd,expected=0,more=None):
        p=subprocess.run(cmd,env=dict(env,**(more or {})),stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=15);assert p.returncode==expected,(p.returncode,p.stdout,cmd);return p.stdout
    def engine(exe,stage,p,a,expect=0):return run([exe,stage,'0',groups,groups,'3','0',str(a),str(p)],expect)
    engine('/tmp/v52-baseline','init',base,2);engine('/tmp/v52-baseline','mutate',base,2)
    def snapshot(p):return hashlib.sha256(p.read_bytes()).hexdigest()
    for case in ['bad-journal','wrong-inode','bad-state','lock','old-reader','enospc','short-write','stale-journal','bad-pool']:
        p=Path(d)/case;shutil.copyfile(base,p);shutil.copyfile(str(base)+'.pool',str(p)+'.pool');cmd=[sys.executable,str(root/'migrate53.py'),str(p),'/tmp/v53-convert'];j=Path(str(p)+'.redo');s=Path(str(p)+'.state');pl=Path(str(p)+'.pool')
        if case=='short-write':run(cmd,more={'SHORT_WRITE':'1'})
        elif case=='enospc':run(cmd,2,{'FAIL_ENOSPC':'1'});assert j.exists();run(cmd)
        elif case=='lock':
            f=open(str(p)+'.lock','w');fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB);b=snapshot(p);run(cmd,2);assert snapshot(p)==b;f.close();run(cmd)
        elif case=='old-reader':
            run(cmd,77,{'CRASH':'busy'});engine('/tmp/v52-baseline','scan0',p,2,2);run(cmd);engine('/tmp/v52-baseline','scan0',p,2,2)
        else:
            run(cmd,77,{'CRASH':'intent'});b=snapshot(p)
            if case=='bad-journal':data=j.read_bytes();j.write_bytes(data[:-1]+bytes([data[-1]^1]))
            if case=='bad-state':data=s.read_bytes();s.write_bytes(data[:-1]+bytes([data[-1]^1]))
            if case=='wrong-inode':tmp=Path(d)/'replacement';shutil.copyfile(p,tmp);os.replace(tmp,p)
            if case=='bad-pool':data=pl.read_bytes();pl.write_bytes(data[:-1]+bytes([data[-1]^1]))
            if case=='stale-journal':
                old=j.read_bytes();run(cmd,77,{'CRASH':'progress'});run(cmd);j.write_bytes(old);b=snapshot(p)
            run(cmd,2);assert snapshot(p)==b;print('PASS fail-closed',case,flush=True);continue
        engine('/tmp/v53-candidate','scan0',p,3);print('PASS',case,flush=True)
print('PASS fault suite')
