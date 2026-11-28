"""Read-only matched planner benchmark; physically initialize one disk shard.
Each comparison begins with advisory eviction of only the disposable base.
"""
import os,pathlib,sys,time,json,threading
from monitor54 import mem,events,avail,tree
from inversion54 import Inversion
from auto54 import Store
from tier54 import MEMORY_FLOOR,DISK_FLOOR
from qualify_global54 import stage,HERE
CG=pathlib.Path('/sys/fs/cgroup');limit=int((CG/'memory.max').read_text())

def initialize(root,groups):
    root.mkdir(exist_ok=False)
    stage('staged54','init',root,0,groups,groups,0,5)
    with Store(root,HERE/'reloc54',1<<20,5):pass
    print('CACHE BASE',json.dumps({'bits':groups*4194304,'allocated':(root/'base').stat().st_blocks*512}),flush=True)

def trial(root,name):
    ev=events();f=os.open(root/'base',os.O_RDONLY)
    try:os.posix_fadvise(f,0,0,os.POSIX_FADV_DONTNEED)
    finally:os.close(f)
    time.sleep(.15);base=mem();peak=[base];rss=[0];stop=threading.Event();samples=[0];low=[False];filepeak=[0]
    def sample():
        while not stop.is_set():
            v=mem();peak[0]=max(peak[0],v);rss[0]=max(rss[0],tree(os.getpid())[0]);samples[0]+=1
            st=dict(x.split() for x in (CG/'memory.stat').read_text().splitlines());filepeak[0]=max(filepeak[0],int(st['file']))
            if v>limit-MEMORY_FLOOR or avail('/mnt/data')<DISK_FLOOR:low[0]=True
            stop.wait(.05)
    th=threading.Thread(target=sample);th.start();t=time.monotonic()
    try:
        with Inversion(root,HERE/name,HERE/'reloc54') as x:
            cur=0
            while cur<x.count:
                if low[0]:raise RuntimeError('guard during preflight')
                n,_=x.plan(cur,True);cur+=n
            assert cur==x.count
    finally:stop.set();th.join()
    assert events()==ev and not low[0]
    print('CACHE TRIAL',json.dumps(dict(planner=name,seconds=time.monotonic()-t,baseline=base,peak=peak[0],delta=peak[0]-base,rss=rss[0],samples=samples[0],file_cache_peak=filepeak[0],end=mem(),frames=cur,memory_events_delta={k:events()[k]-ev[k] for k in ev})),flush=True)

if __name__=='__main__':
    mode,root,*args=sys.argv[1:];root=pathlib.Path(root)
    if mode=='init':initialize(root,int(args[0]))
    elif mode=='trial':trial(root,args[0])
    else:raise ValueError(mode)
