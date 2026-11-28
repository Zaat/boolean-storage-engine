"""Exercise bounded global execution across close/reopen with existing fixtures."""
import os,pathlib,tempfile
from test_global_invert54 import fixture,coordinator,verify_global,complement,WORKER,PLANNER,reject,child
from global_auto54 import GlobalAuto
from reserve54 import provision,release
from test_resource54 import anchors

def run(cut=None):
    os.environ['INV_RESERVE']='shared'
    with tempfile.TemporaryDirectory(prefix='chunk54-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='chunk54-',dir='/dev/shm') as r:
        m,roots,before=fixture(d,r,2)
        for a in anchors(roots):provision(a)
        with coordinator(m) as x:x.start()
        if cut:child(m,cut)
        count=0;commits=0
        while True:
            with coordinator(m) as x:
                done=x.run(max_chunks=1);commits+=x.chunks
                assert x.chunks<=1
            count+=1
            if done:break
            assert pathlib.Path(str(m)+'.inversion').exists()
            reject(lambda:GlobalAuto(m,WORKER));assert count<100
        verify_global(m,roots,[complement(v) for v in before])
        with coordinator(m) as x:assert not x.run(max_chunks=1)
        for a in anchors(roots):release(a)
        print('CHUNK RESUME PASS',cut,count,'reopens',commits,'commits',flush=True)
if __name__=='__main__':
    for cut in (None,'local:0:half-data','local:1:half-data','local:0:cursor-rename'):run(cut)
