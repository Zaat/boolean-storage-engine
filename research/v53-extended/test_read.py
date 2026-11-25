import sys,tempfile,subprocess,os,random,hashlib,copy,struct
from pathlib import Path
from read_global import query,G
MASK=(1<<64)-1
def mix(x):
 x=(x+0x9e3779b97f4a7c15)&MASK;x=((x^(x>>30))*0xbf58476d1ce4e5b9)&MASK;x=((x^(x>>27))*0x94d049bb133111eb)&MASK;return x^(x>>31)
# Independently reconstruct the test oracle, never passed to read API.
def corpus(g):
 prev=mix(g^0xA24BAED4963EE407)&1;words=[]
 for j in range(65536):
  x=MASK
  for k in range(4):x&=mix((g*65536+j)*8+k)
  for shift in (1,2,4,8,16,32):x=(x^(x<<shift))&MASK
  if prev:x^=MASK
  words.append(x);prev=x>>63
 return words
engine=sys.argv[1];reader=sys.argv[2];rng=random.Random(53);n=4;total=n*G;words=[corpus(g) for g in range(n)]
flips=[mix(j+12354789)%total for j in range(4000)];flips[:5]=[0,total-1,G-1,G,mix(5+12354789)%total]
addresses=[0,1,G-1,G,G+1,2*G-1,2*G,3*G-1,3*G,total-1]+[rng.randrange(total) for _ in range(1000)]+flips+[0,G-1,0];rng.shuffle(addresses)
def expected():return [(words[a//G][a%G//64]>>(a%64))&1 for a in addresses]
with tempfile.TemporaryDirectory(prefix='read53-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='read53-',dir='/dev/shm') as r:
 paths=[str(Path(d)/'s0'),str(Path(r)/'s1'),str(Path(d)/'s2'),str(Path(r)/'s3')];m={'shards':[{'first':i,'groups':1,'path':p} for i,p in enumerate(paths)]}
 def run(stage):
  for i,p in enumerate(paths):
   result=subprocess.run([engine,stage,str(i),'1',str(n),'3','0',str(2 if i%2 else 3),p],env=dict(os.environ,V49_WORKERS='2'),capture_output=True,text=True,timeout=15);assert result.returncode==0,result.stdout+result.stderr
 def hashes():return [hashlib.file_digest(open(p+s,'rb'),'sha256').hexdigest() for p in paths for s in ('','.pool')]
 def check(label):
  before=hashes();assert query(m,addresses,reader)==expected();assert hashes()==before;print('PASS',label,len(addresses),'queries, bytes unchanged',flush=True)
 run('init');check('init')
 run('mutate')
 for a in flips:words[a//G][a%G//64]^=1<<(a%64)
 run('scan0');check('mutated');run('invert')
 words=[[x^MASK for x in w] for w in words];run('scan1');check('inverted')
 for bad,a in [(m,[-1]),(m,[total]),({'shards':[]},[0]),({'shards':[dict(m['shards'][0],first=1)]},[0]),({'shards':[m['shards'][0],dict(m['shards'][0],first=1)]},[0]),({'shards':[dict(m['shards'][0],groups=2)]},[0])]:
  try:query(bad,a,reader)
  except (ValueError,subprocess.CalledProcessError):pass
  else:raise AssertionError('bad manifest/query accepted')
 # Corrupt an owned base header and confirm rejection before serving queries.
 with open(paths[0],'r+b') as f:f.write(b'badmagic')
 try:query(m,[0],reader)
 except ValueError:pass
 else:raise AssertionError('corrupt header accepted')
 print('PASS 7 negative manifest/address cases; 4 shards, disk+RAM, RUN6+PAIR3')
