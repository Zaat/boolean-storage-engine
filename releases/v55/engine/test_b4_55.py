"""Independent local file fixtures, no user data, no network. B4 pilot, not capacity record."""
import gzip,hashlib,json,pathlib,random,subprocess,tempfile,os
from test_packed import snap,modified,WORKER,drain
from auto54 import Store
from inversion54 import Inversion
from reserve54 import provision
H=pathlib.Path(__file__).resolve().parent; G=524288
files=[pathlib.Path('/usr/bin/bash'),pathlib.Path('/usr/bin/gcc'),pathlib.Path('/usr/share/common-licenses/GPL-3'),pathlib.Path('/usr/share/doc/gcc-14/copyright')]
source={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
text=b'\n'.join(p.read_bytes() for p in files[2:]);binary=b''.join(p.read_bytes() for p in files[:2]);rng=random.Random(0xB455)
fixtures={'executables':binary,'license-text':text,'gzip-text':gzip.compress(text,mtime=0),'independent-random':rng.randbytes(G)}
neg=bytes.maketrans(bytes(range(256)),bytes(reversed(range(256))))
for name,raw in fixtures.items():
 with tempfile.TemporaryDirectory(prefix='b4-55-',dir='/mnt/data') as d:
  r=pathlib.Path(d); data=raw+bytes(-len(raw)%G); inp=r/'input';inp.write_bytes(data)
  subprocess.run([H/'import55',inp,r/'base',r/'base.pool'],check=True)
  base=(r/'base').stat().st_blocks*512; inp.unlink(); provision(r)
  with Store(r,WORKER,2<<20,7) as s:
   assert snap(s)==data
   # Keep a few pool entries and force real relocated frames; arbitrary data oracle.
   flips=list(range(0,512*64,64))+[32768,65536,65537,len(data)*8-1];s.flip(flips);s.compact(force=True);assert s.mapping
   s.flip([1,32768+64]);flips += [1,32768+64];assert s.pool
   want=modified(data,flips);assert snap(s)==want
  with Inversion(r,H/'invert54',WORKER,2048,reserved=True) as x:x.start();assert x.run()
  with Store(r,WORKER) as s:assert snap(s)==want.translate(neg)
  with Inversion(r,H/'invert54',WORKER,2048,reserved=True) as x:x.start();assert x.run()
  with Store(r,WORKER) as s:assert snap(s)==want;s.flip(flips);drain(s);assert snap(s)==data
  print('B4 PASS',json.dumps(dict(name=name,source_bytes=len(raw),padded_bytes=len(data),source_sha256=hashlib.sha256(raw).hexdigest(),base_alloc=base,mutations=len(flips),source_files=source if name!='independent-random' else {})),flush=True)
