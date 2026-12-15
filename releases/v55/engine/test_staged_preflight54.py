"""Read-only staged preflight must not allow stale evidence or premature writes."""
import json,os,pathlib,subprocess,sys,tempfile
from test_global_invert54 import fixture,coordinator,verify_global,complement,WORKER,reject
from auto54 import Store
from global_auto54 import GlobalAuto
from reserve54 import provision
from test_resource54 import anchors

def run(point=None):
    os.environ['INV_RESERVE']='shared';os.environ['TEST_MODE']='6'
    with tempfile.TemporaryDirectory(prefix='q4-preflight-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='q4-preflight-',dir='/dev/shm') as e:
        m,roots,before=fixture(d,e)
        for r in anchors(roots):provision(r)
        with coordinator(m) as x:x.start_staged()
        reject(lambda:GlobalAuto(m,WORKER))
        with coordinator(m) as x:
            try:x.run();raise AssertionError('early inversion')
            except ValueError as ex:assert 'preflight' in str(ex)
        if point:
            p=subprocess.run([sys.executable,__file__,'child',str(m),point],stdout=subprocess.DEVNULL);assert p.returncode==91,(point,p.returncode)
        steps=0
        while True:
            with coordinator(m) as x:
                s=x.state();assert s['phase'] in ('preflight','barriers');old=s['cursor'];done=x.preflight_step(1);new=x.state()
                assert done==(new['phase']=='barriers')
                if not done:assert new['cursor']==old+1
            # Read-only preflight does not alter any authoritative data.
            for r,b in zip(roots,before):
                from test_inversion54 import verify
                verify(r,b)
            steps+=1
            if done:break
            assert steps<=4
        with coordinator(m) as x:assert x.run()
        verify_global(m,roots,[complement(v) for v in before])
        print('STAGED PREFLIGHT PASS',point,steps,'resume slices',flush=True)

def stale():
    os.environ['INV_RESERVE']='shared';os.environ['TEST_MODE']='6'
    with tempfile.TemporaryDirectory(prefix='q4-preflight-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='q4-preflight-',dir='/dev/shm') as e:
        m,roots,before=fixture(d,e)
        for r in anchors(roots):provision(r)
        with coordinator(m) as x:x.start_staged();assert not x.preflight_step(1)
        with Store(roots[0],WORKER) as s:s.flip([0])
        with coordinator(m) as x:
            try:x.preflight_step(1);raise AssertionError('stale preflight')
            except ValueError:pass
            x.cancel_preflight()
        from test_auto54 import modified
        before[0]=modified(before[0],[0]);verify_global(m,roots,before)
        with coordinator(m) as x:x.start_staged();assert x.preflight_step(4);assert x.run()
        verify_global(m,roots,[complement(v) for v in before])
        print('STAGED PREFLIGHT stale mutation rejected; safe cancellation and fresh start PASS',flush=True)
if __name__=='__main__':
    if len(sys.argv)>1 and sys.argv[1]=='child':
        with coordinator(sys.argv[2]) as x:x.preflight_step(4,sys.argv[3])
    else:
        for point in (None,'preflight-cursor-write','preflight-cursor-rename','preflight-shard-2','preflight-complete-rename'):run(point)
        stale()
