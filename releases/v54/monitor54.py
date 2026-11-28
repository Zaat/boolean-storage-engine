"""Sample actual process-tree and tier use for a disposable command; no reset of shared cgroup counters."""
import json,os,pathlib,subprocess,sys,time,resource
CG=pathlib.Path('/sys/fs/cgroup')
def avail(path):
    s=os.statvfs(path);return s.f_bavail*s.f_frsize
def events():return {k:int(v) for k,v in (l.split() for l in (CG/'memory.events').read_text().splitlines())}
def mem():return int((CG/'memory.current').read_text())
def tree(pid):
    seen=set(); todo=[pid]; rss=0; largest=0
    while todo:
        n=todo.pop()
        if n in seen:continue
        seen.add(n)
        try:
            lines=pathlib.Path(f'/proc/{n}/status').read_text().splitlines();v=next(int(l.split()[1])*1024 for l in lines if l.startswith('VmRSS:'));rss+=v;largest=max(largest,v)
            for t in pathlib.Path(f'/proc/{n}/task').iterdir():todo.extend(map(int,(t/'children').read_text().split()))
        except (OSError,StopIteration,ProcessLookupError):pass
    return rss,largest
if __name__=='__main__':
    out=pathlib.Path(sys.argv[1]);cmd=sys.argv[2:];assert cmd
    base=mem();d0=avail('/mnt/data');r0=avail('/dev/shm');ev=events();samples=0;peak=base;dr=d0;rr=r0;rss=0;one=0;t0=time.monotonic()
    with out.open('w') as f:
        p=subprocess.Popen(cmd,stdout=f,stderr=subprocess.STDOUT)
        while True:
            peak=max(peak,mem());dr=min(dr,avail('/mnt/data'));rr=min(rr,avail('/dev/shm'));a,b=tree(p.pid);rss=max(a,rss);one=max(b,one);samples+=1
            if p.poll() is not None:break
            time.sleep(.05)
        delta={k:v-ev.get(k,0) for k,v in events().items()}
        data=dict(command=cmd,exit=p.returncode,seconds=time.monotonic()-t0,samples=samples,interval_s=.05,cgroup_start=base,cgroup_peak_sampled=peak,cgroup_end=mem(),process_tree_rss_peak_sampled=rss,largest_process_rss_peak_sampled=one,child_maxrss_KiB=resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss,disk_free_start=d0,disk_free_min_sampled=dr,tmpfs_free_start=r0,tmpfs_free_min_sampled=rr,disk_free_end=avail('/mnt/data'),tmpfs_free_end=avail('/dev/shm'),memory_events_delta=delta)
        f.write('RESOURCE '+json.dumps(data)+'\n');print(json.dumps(data),flush=True)
    sys.exit(p.returncode)
