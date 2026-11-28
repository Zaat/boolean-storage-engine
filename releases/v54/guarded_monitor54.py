"""Bounded resource telemetry for foreground staged tests. Never launches detached work."""
import json,os,pathlib,subprocess,sys,time,resource
from monitor54 import avail,events,mem,tree
from run_qualification54 import safe,stop

def run(out,cmd,timeout=25):
    if not safe():raise RuntimeError('preflight resource guard')
    base=mem();d0=avail('/mnt/data');r0=avail('/dev/shm');ev=events();samples=0;peak=base;dr=d0;rr=r0;rss=one=0;t0=time.monotonic();reason=''
    with open(out,'w') as f:
        p=subprocess.Popen(cmd,stdout=f,stderr=subprocess.STDOUT,start_new_session=True)
        try:
            while True:
                c=mem();d=avail('/mnt/data');r=avail('/dev/shm');peak=max(peak,c);dr=min(dr,d);rr=min(rr,r);a,b=tree(p.pid);rss=max(rss,a);one=max(one,b);samples+=1
                if p.poll() is not None:break
                if not safe(c,d,r):reason='resource guard';stop(p);break
                if time.monotonic()-t0>timeout:reason='timeout';stop(p);break
                time.sleep(.05)
        finally:
            if p.poll() is None:stop(p)
        delta={k:v-ev.get(k,0) for k,v in events().items()}
        data=dict(command=cmd,exit=p.returncode,reason=reason,seconds=time.monotonic()-t0,samples=samples,interval_s=.05,cgroup_start=base,cgroup_peak_sampled=peak,cgroup_end=mem(),process_tree_rss_peak_sampled=rss,largest_process_rss_peak_sampled=one,child_maxrss_KiB=resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss,disk_free_start=d0,disk_free_min_sampled=dr,tmpfs_free_start=r0,tmpfs_free_min_sampled=rr,disk_free_end=avail('/mnt/data'),tmpfs_free_end=avail('/dev/shm'),memory_events_delta=delta)
        f.write('RESOURCE '+json.dumps(data)+'\n');f.flush();os.fsync(f.fileno());print(json.dumps(data),flush=True)
    return 0 if p.returncode==0 and not reason and not any(delta.get(k,0) for k in ('max','oom','oom_kill','oom_group_kill')) else 1
if __name__=='__main__':sys.exit(run(sys.argv[1],sys.argv[2:]))
