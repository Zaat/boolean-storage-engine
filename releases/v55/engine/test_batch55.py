"""Actual wide transactions, process-death recovery and reference checks."""
import os, pathlib, subprocess, sys, tempfile, hashlib
from inversion54 import Inversion
from test_auto54 import init,WORKER,ENGINE
from reserve54 import provision
from test_inversion54 import PLANNER

def child(r,point):
    with Inversion(r,PLANNER,WORKER,2048,reserved=True) as x:x.run(point)

def tests(parent):
    for point in os.getenv('WIDE_CUTS','reserve-half,redo-rename,half-data,data-sync,cursor-rename,retire-sync').split(','):
        with tempfile.TemporaryDirectory(prefix='wide55-',dir=parent) as d:
            r=pathlib.Path(d); groups=20; init(r,6,3,groups=groups); provision(r)
            before=hashlib.sha256((r/'base').read_bytes()).hexdigest()
            # Match native verifier's 4000 flip oracle by verifying unmutated base directly.
            with Inversion(r,PLANNER,WORKER,2048,reserved=True) as x:
                x.start(); n,_=x.plan(0);assert n==2048
            p=subprocess.run([sys.executable,__file__,'child',str(r),point]);assert p.returncode==91,(point,p.returncode)
            # Recovery using the original 1024 requested size must accept the already-published wide journal.
            with Inversion(r,PLANNER,WORKER,1024,reserved=True) as x:assert x.run();assert not x.run()
            # Compare native inverted orientation of every physical frame with frozen oracle, no pool flips.
            out=subprocess.check_output([str(ENGINE),'scan1','0',str(groups),str(groups),'3','0','6',str(r/'base')],env=dict(os.environ,V52_UNMUTATED='1'),text=True)
            assert 'PASS stage=scan1' in out and 'errors=0' in out
            with Inversion(r,PLANNER,WORKER,2048,reserved=True) as x:x.start();assert x.run()
            assert before==hashlib.sha256((r/'base').read_bytes()).hexdigest()
            print(parent,point,'2048 frame process-death and full scan, double inversion PASS',flush=True)
if __name__=='__main__':
    if sys.argv[1]=='child':child(pathlib.Path(sys.argv[2]),sys.argv[3])
    else:tests(sys.argv[1])
