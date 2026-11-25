import os, pathlib, subprocess, tempfile, time, json, shutil, re, sys
root=pathlib.Path(__file__).resolve().parent; cg=pathlib.Path('/sys/fs/cgroup'); cap=int((cg/'memory.max').read_text()); harddisk=1073741824; hardram=536870912
# One disposable backing at a time; no near-limit allocation.
def trial(mode,seed,groups,profile,exe):
    env=dict(os.environ,V49_WORKERS='2'); totals={}; peak=0; minfree=10**20; events0=(cg/'memory.events').read_text()
    with tempfile.TemporaryDirectory(prefix='v54-bench-',dir='/mnt/data') as work:
        base=pathlib.Path(work)/'store'; log=root/f'p{profile}-s{seed}-m{mode}-g{groups}.log'
        with log.open('w') as f:
            for stage in ['init','mutate','scan0','invert','scan1']:
                if shutil.disk_usage(work).free < harddisk+300000000: raise RuntimeError('disk preflight')
                t=time.monotonic(); proc=subprocess.Popen([exe,stage,'0',str(groups),str(groups),str(profile),str(seed),str(mode),str(base)],stdout=f,stderr=subprocess.STDOUT,env=env)
                while proc.poll() is None:
                    mem=int((cg/'memory.current').read_text()); free=shutil.disk_usage(work).free; peak=max(peak,mem); minfree=min(minfree,free)
                    if mem>cap-hardram or free<harddisk or time.monotonic()-t>25:
                        proc.kill();proc.wait();raise RuntimeError('guard stopped '+stage)
                    time.sleep(.02)
                totals[stage]=time.monotonic()-t
                if proc.returncode: raise RuntimeError(f'{stage} rc {proc.returncode} see {log}')
        out=log.read_text(); assert out.count('PASS stage=')==5
        size=sum(x.stat().st_blocks*512 for x in [base, pathlib.Path(str(base)+'.pool')]); rss=max(map(int,re.findall(r'rss_KiB=(\d+)',out)))
        result=dict(mode=mode,seed=seed,profile=profile,groups=groups,bits=groups*4194304,seconds=totals,total=sum(totals.values()),backing=size,rss_kib=rss,peak_cgroup=peak,min_disk_free=minfree,log=log.name,events_before=events0,events_after=(cg/'memory.events').read_text())
        print(json.dumps(result),flush=True); return result
if __name__=='__main__':
    mode,seed,groups,profile=map(int,sys.argv[1:5]); result=trial(mode,seed,groups,profile,sys.argv[5] if len(sys.argv)>5 else ('/tmp/v53-base' if mode==3 else '/tmp/v54-int'))
    (root/f'p{profile}-s{seed}-m{mode}-g{groups}.json').write_text(json.dumps(result,indent=2)+'\n')
