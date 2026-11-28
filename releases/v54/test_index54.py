"""Matched physical-byte regression for the compact resident index."""
import hashlib,json,os,pathlib,re,struct,subprocess,sys,tempfile,time
HERE=pathlib.Path(__file__).resolve().parent
STAGES=('init','mutate','scan0','invert','scan1')

def sha(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1<<20),b''):h.update(b)
    return h.hexdigest()

def stage(exe,name,p,groups,profile,mode,seed):
    t=time.monotonic();r=subprocess.run([HERE/exe,name,'0',str(groups),str(groups),str(profile),str(seed),str(mode),p],env=dict(os.environ,V49_WORKERS='2'),check=True,stdout=subprocess.PIPE,text=True)
    assert 'PASS stage='+name in r.stdout
    return {'elapsed':time.monotonic()-t,'rss_KiB':int(re.search(r'rss_KiB=(\d+)',r.stdout)[1]),'output':r.stdout}

def pair(groups,profile,mode,seed=0,san=False,reverse=False):
    with tempfile.TemporaryDirectory(prefix='index54-',dir='/mnt/data') as d:
        root=pathlib.Path(d);exes=['staged54-old','staged54-san' if san else 'staged54'];names=[root/'old',root/'new'];results=[{},{}]
        for k,name in enumerate(STAGES):
            order=(1,0) if (k+reverse)%2 else (0,1)
            for i in order:results[i][name]=stage(exes[i],name,names[i],groups,profile,mode,seed)
            assert sha(names[0])==sha(names[1]) and sha(root/'old.pool')==sha(root/'new.pool'),name
        payload={'bits':groups*4194304,'profile':profile,'mode':mode,'seed':seed,'san':san,'allocation':names[0].stat().st_blocks*512,'old_index_bytes':groups*128*16,'new_index_bytes':groups*128*(16 if mode==3 else 8),'old_total':sum(x['elapsed'] for x in results[0].values()),'new_total':sum(x['elapsed'] for x in results[1].values()),'stages':results}
        return payload

def profiles(san='0'):
    for mode in map(int,os.getenv('MODES','3,4,5').split(',')):
        for profile in range(6):
            r=pair(2,profile,mode,san=san=='1');print('PASS',mode,profile,'san='+san,'5 exact physical stage hashes; native full verification',flush=True)

def bench(groups,seed,mode='4',reverse='0'):
    print('BENCH PASS',json.dumps(pair(int(groups),3,int(mode),int(seed),reverse=reverse=='1')),flush=True)

def resident(groups,mode='4'):
    groups=int(groups);mode=int(mode)
    with tempfile.TemporaryDirectory(prefix='index54-',dir='/mnt/data') as d:
        p=pathlib.Path(d)/'base';stage('staged54','init',p,groups,3,mode,0)
        fd=os.open(p,os.O_RDONLY);count=groups*128;results=[]
        try:
            for exe in ('reloc54-old','reloc54','invert54-old','invert54'):
                planner=exe.startswith('invert');args=[HERE/exe]+(['serve'] if planner else [])+[str(fd)]
                t=time.monotonic();pr=subprocess.Popen(args,pass_fds=(fd,),stdin=subprocess.PIPE,stdout=subprocess.PIPE)
                try:
                    ready=pr.stdout.read(8) if planner else pr.stdout.readline();assert ready==(struct.pack('<Q',count) if planner else f'READY {groups*4194304}\n'.encode())
                    startup=time.monotonic()-t
                    status=pathlib.Path(f'/proc/{pr.pid}/status').read_text();rss=int(re.search(r'VmRSS:\s+(\d+)',status)[1]);anon=int(re.search(r'RssAnon:\s+(\d+)',status)[1])
                    t=time.monotonic();h=hashlib.sha256()
                    if planner:
                        for first in (0,count//2,count-1024):
                            pr.stdin.write(struct.pack('<3Q',first,1024,0));pr.stdin.flush();head=pr.stdout.read(48);_,_,_,ni,_,nd=struct.unpack('<6Q',head);raw=pr.stdout.read(2*(ni+nd));assert len(raw)==2*(ni+nd);h.update(head+raw)
                    else:
                        import random
                        rng=random.Random(54)
                        for _ in range(256):
                            pr.stdin.write(f'B {rng.randrange(count)}\n'.encode());pr.stdin.flush();raw=pr.stdout.readline();assert len(raw)==8193;h.update(raw)
                    elapsed=time.monotonic()-t;pr.stdin.close();assert pr.wait(timeout=5)==0
                    results.append(dict(exe=exe,rss_KiB=rss,anon_KiB=anon,startup=startup,elapsed=elapsed,hash=h.hexdigest()))
                finally:
                    if pr.poll() is None:pr.kill();pr.wait()
                    pr.stdout.close()
            assert results[0]['hash']==results[1]['hash'] and results[2]['hash']==results[3]['hash']
            print('RESIDENT PASS',json.dumps(dict(bits=groups*4194304,mode=mode,frames=count,base_alloc=p.stat().st_blocks*512,old_index=count*16,new_index=count*(8 if mode>=4 else 16),workers=results)),flush=True)
        finally:os.close(fd)

def rejects():
    import shutil
    with tempfile.TemporaryDirectory(prefix='index54-',dir='/mnt/data') as d:
        root=pathlib.Path(d);p=root/'base';stage('staged54','init',p,2,3,4,0)
        for kind in ('reserved-bits','overlap','zero-length','bad-mode','truncated-index','trailing'):
            q=root/'corrupt';shutil.copyfile(p,q)
            with q.open('r+b') as f:
                f.seek(32);off,meta=struct.unpack('<II',f.read(8));f.seek(32)
                if kind=='reserved-bits':f.write(struct.pack('<II',off,meta|(1<<26)))
                elif kind=='overlap':f.write(struct.pack('<II',off+8,meta))
                elif kind=='zero-length':f.write(struct.pack('<II',off,meta&~8191))
                elif kind=='bad-mode':f.write(struct.pack('<II',off,(meta&~(7<<23))|(7<<23)))
                elif kind=='truncated-index':f.truncate(40)
                else:f.seek(0,2);f.write(b'X')
            fd=os.open(q,os.O_RDONLY)
            try:
                for exe in ('reloc54','invert54','reloc54-san','invert54-san'):
                    proc=subprocess.run([HERE/exe]+(['serve'] if exe.startswith('invert') else [])+[str(fd)],pass_fds=(fd,),input=b'',stdout=subprocess.PIPE,stderr=subprocess.PIPE)
                    assert proc.returncode==2 and not proc.stdout and b'FAIL' in proc.stderr and b'AddressSanitizer' not in proc.stderr, (kind,exe,proc.returncode,proc.stderr)
                print(kind,'4 reader/planner binaries rejected before readiness PASS',flush=True)
            finally:os.close(fd)

if __name__=='__main__':globals()[sys.argv[1]](*sys.argv[2:])
