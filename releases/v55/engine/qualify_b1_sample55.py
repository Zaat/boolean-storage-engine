"""Physical sample of frozen B1 workload, V54 native engine (not V34)."""
import pathlib,tempfile,os,subprocess,time,json
HERE=pathlib.Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix='b1sample55-',dir='/mnt/data') as d:
 p=pathlib.Path(d)/'base'; groups=128; timings={}; t0=time.monotonic()
 for stage in ('init','mutate','scan0','invert','scan1'):
  t=time.monotonic();out=subprocess.check_output([HERE/'staged54',stage,'0',str(groups),str(groups),'1','0','6',p],env=dict(os.environ,V49_WORKERS='4'),text=True);print(out,end='',flush=True);assert 'PASS stage='+stage in out;timings[stage]=time.monotonic()-t
 a=p.stat().st_blocks*512;pool=(p.parent/'base.pool').stat().st_blocks*512
 print('B1 SAMPLE PASS',json.dumps(dict(bits=groups*4194304,base_alloc=a,pool_alloc=pool,total_alloc=a+pool,stages=timings,elapsed=time.monotonic()-t0)),flush=True)
