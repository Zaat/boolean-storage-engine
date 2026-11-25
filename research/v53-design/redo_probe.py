#!/usr/bin/env python3
"""Disposable protocol model, NOT V53 engine/migration; no live paths accepted."""
import base64, hashlib, json, os, pathlib, random, struct, subprocess, sys, tempfile, zlib
N=16; RAW=65536; ENTRY=struct.Struct('<QQ'); BASE=N*ENTRY.size
POINTS=('journal_temp','intent','payload_partial','payload','index','data_sync','checkpoint','unlink','truncate','final')
def sha(b): return hashlib.sha256(b).hexdigest()
def syncdir(p):
    fd=os.open(p,os.O_DIRECTORY|os.O_RDONLY)
    try: os.fsync(fd)
    finally: os.close(fd)
def writeall(fd,b,off):
    while b:
        n=os.pwrite(fd,b,off); assert n>0; b=b[n:]; off+=n
def atomic(p,obj,hook=lambda:None):
    t=p.with_suffix('.tmp'); data=json.dumps(obj,sort_keys=True,separators=(',',':')).encode()
    with t.open('wb') as f: f.write(data); f.flush(); os.fsync(f.fileno())
    hook(); os.replace(t,p); syncdir(p.parent)
def trip(name):
    if os.getenv('PROBE_KILL')==name: os._exit(77)
def load(p): return json.loads(p.read_text())
def payload(i):
    r=random.Random(i); a=r.randbytes(RAW//2 if i%2 else RAW//8); return (a*((RAW+len(a)-1)//len(a)))[:RAW]
def init(p):
    with (p/'data').open('wb') as f:
        for i in range(N): f.write(ENTRY.pack(BASE+i*RAW,RAW))
        for i in range(N): f.write(payload(i))
        f.flush(); os.fsync(f.fileno())
    atomic(p/'state.json',{'next':0,'dst':BASE,'complete':False})
def verify(p):
    s=load(p/'state.json'); fd=os.open(p/'data',os.O_RDONLY)
    try:
        end=BASE
        for i in range(N):
            off,n=ENTRY.unpack(os.pread(fd,ENTRY.size,i*ENTRY.size)); b=os.pread(fd,n,off)
            if i<s['next']:
                assert off==end and zlib.decompress(b)==payload(i); end+=n
            else: assert off==BASE+i*RAW and n==RAW and b==payload(i)
        assert end==s['dst']
        if s['complete']: assert s['next']==N and os.fstat(fd).st_size==end
    finally: os.close(fd)
def run(p):
    s=load(p/'state.json'); jpath=p/'redo.json'; fd=os.open(p/'data',os.O_RDWR)
    try:
        while s['next']<N or jpath.exists():
            if jpath.exists():
                j=load(jpath); body=j['body']; assert sha(json.dumps(body,sort_keys=True).encode())==j['sha']; i=body['i']; off=body['off']; b=base64.b64decode(body['data']); assert len(b)==body['len']; assert sha(b)==body['payload_sha']; assert s['next'] in (i,i+1)
            else:
                i=s['next']; src,n=ENTRY.unpack(os.pread(fd,ENTRY.size,i*ENTRY.size)); old=os.pread(fd,n,src); assert old==payload(i); b=zlib.compress(old,1); assert zlib.decompress(b)==old; off=s['dst']; assert off<=src and off+len(b)<=src+n
                body={'i':i,'off':off,'len':len(b),'data':base64.b64encode(b).decode(),'payload_sha':sha(b)}
                atomic(jpath,{'body':body,'sha':sha(json.dumps(body,sort_keys=True).encode())},lambda:trip('journal_temp')); trip('intent')
            # Committed redo is authoritative. Replaying exact bytes is idempotent.
            if s['next']==i:
                assert off==s['dst']; mid=len(b)//2; writeall(fd,b[:mid],off); trip('payload_partial'); writeall(fd,b[mid:],off+mid); trip('payload'); writeall(fd,ENTRY.pack(off,len(b)),i*ENTRY.size); trip('index'); os.fsync(fd); trip('data_sync'); assert os.pread(fd,len(b),off)==b; assert ENTRY.unpack(os.pread(fd,ENTRY.size,i*ENTRY.size))==(off,len(b)); s={'next':i+1,'dst':off+len(b),'complete':False}; atomic(p/'state.json',s); trip('checkpoint')
            else: assert s['dst']==off+len(b) and os.pread(fd,len(b),off)==b and ENTRY.unpack(os.pread(fd,ENTRY.size,i*ENTRY.size))==(off,len(b))
            jpath.unlink(); syncdir(p); trip('unlink')
        verify(p); os.ftruncate(fd,s['dst']); os.fsync(fd); trip('truncate'); s['complete']=True; atomic(p/'state.json',s); trip('final'); verify(p)
    finally: os.close(fd)
def main():
    if len(sys.argv)==3 and sys.argv[1]=='child':
        p=pathlib.Path(sys.argv[2]); assert p.name.startswith('v53-redo-') and (p/'probe-owned').is_file(); run(p); return
    for root in ('/mnt/data','/dev/shm'):
        for point in ('none',)+POINTS:
            with tempfile.TemporaryDirectory(prefix='v53-redo-',dir=root) as t:
                p=pathlib.Path(t); (p/'probe-owned').touch(); init(p); before=(p/'data').stat().st_blocks*512; env=dict(os.environ,PROBE_KILL=point); a=subprocess.run([sys.executable,__file__,'child',t],env=env,timeout=5); assert a.returncode==(0 if point=='none' else 77),a.returncode
                b=subprocess.run([sys.executable,__file__,'child',t],env=dict(os.environ,PROBE_KILL='none'),timeout=5); assert b.returncode==0; verify(p); after=(p/'data').stat().st_blocks*512; assert after<before; print(root,point,'PASS',before,after,flush=True)
if __name__=='__main__': main()
