import os,sys,tempfile,subprocess,time,json,hashlib
from pathlib import Path
root=Path(__file__).parent; groups=int(sys.argv[1]); seed=int(sys.argv[2]); order=sys.argv[3]; label=sys.argv[4]; prof=int(sys.argv[5]) if len(sys.argv)>5 else 3
res=[]
for kind in order:
 exe='/tmp/v53-candidate' if kind=='r' else '/tmp/v53-plus'
 with tempfile.TemporaryDirectory(prefix='v53-plus-',dir='/mnt/data') as d:
  env=dict(os.environ,V49_WORKERS='2'); t=time.monotonic(); logs=[]; elapsed={}; hashes={}
  for stage in ['init','mutate','scan0','invert','scan1']:
   begin=time.monotonic(); p=subprocess.run([exe,stage,'0',str(groups),str(groups),str(prof),str(seed),'3',d+'/data'],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=25); elapsed[stage]=time.monotonic()-begin; logs.append(p.stdout); assert p.returncode==0,(stage,p.stdout)
   if stage in ['init','mutate','invert']:
    hashes[stage]=[hashlib.file_digest(open(d+'/'+f,'rb'),'sha256').hexdigest() for f in ['data','data.pool']]
  backing=sum(os.stat(d+'/'+f).st_blocks*512 for f in ['data','data.pool']); result={'kind':kind,'groups':groups,'seed':seed,'profile':prof,'wall_including_hash':time.monotonic()-t,'stage_sum':sum(elapsed.values()),'allocated':backing,'stages':elapsed,'hashes':hashes}; (root/'logs'/f'{label}-{kind}.txt').write_text(''.join(logs)+'\n'+json.dumps(result)+'\n'); print(json.dumps({k:v for k,v in result.items() if k!='hashes'}),flush=True);res.append(result)
assert res[0]['hashes']==res[1]['hashes'] and res[0]['allocated']==res[1]['allocated'],'byte compatibility'
print('PASS exact physical SHA256 equality at all three write stages')
