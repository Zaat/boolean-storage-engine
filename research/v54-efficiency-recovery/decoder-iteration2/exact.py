import tempfile,pathlib,hashlib,subprocess,os
root=pathlib.Path(__file__).resolve().parent
for p in range(6):
 with tempfile.TemporaryDirectory(dir='/mnt/data',prefix='v54-exact-') as d:
  paths=[pathlib.Path(d)/n for n in ('old','new')]
  for stage in ('init','mutate','scan0','invert','scan1'):
   for name,store in zip(('old','new'),paths):
    r=subprocess.run([str(root/name),stage,'0','4','4',str(p),'0','5',str(store)],env=dict(os.environ,V49_WORKERS='2'),capture_output=True,text=True,timeout=15)
    assert r.returncode==0 and 'PASS stage=' in r.stdout,(p,stage,r.stdout,r.stderr)
   for suffix in ('','.pool'):
    h=[hashlib.sha256(pathlib.Path(str(x)+suffix).read_bytes()).hexdigest() for x in paths];assert h[0]==h[1],(p,stage,suffix,h)
   print(f'profile={p} stage={stage} base/pool SHA256 match PASS',flush=True)
