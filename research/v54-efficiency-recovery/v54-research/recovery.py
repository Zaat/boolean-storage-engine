"""Isolated V54 bounded after-image redo prototype; no engine integration.
Single owner, one 4 KiB page per transaction, disposable stores only.
"""
import hashlib, json, os, pathlib, struct, subprocess, sys, tempfile
PAGE=4096
MAGIC=b'V54REDO1'
FMT=struct.Struct('<8sQQQ')
def die(point,wanted):
    if point==wanted: os._exit(91)
def dirsync(root):
    fd=os.open(root,os.O_DIRECTORY);os.fsync(fd);os.close(fd)
def atomic(root,name,data,cut='',prefix=''):
    tmp=root/(name+'.tmp')
    with tmp.open('wb') as f:
        f.write(data);die(prefix+'-write',cut);f.flush();os.fsync(f.fileno());die(prefix+'-sync',cut)
    os.replace(tmp,root/name);die(prefix+'-rename',cut);dirsync(root);die(prefix+'-dirsync',cut)
def epoch(root):
    data=(root/'epoch').read_bytes()
    if len(data)!=8: raise ValueError('epoch length')
    return struct.unpack('<Q',data)[0]
def record(old,page,data):
    head=FMT.pack(MAGIC,old,old+1,page)+data
    return head+hashlib.sha256(head).digest()
def parse(root):
    raw=(root/'redo').read_bytes()
    if len(raw)!=FMT.size+PAGE+32 or hashlib.sha256(raw[:-32]).digest()!=raw[-32:]:raise ValueError('journal integrity')
    magic,old,new,page=FMT.unpack_from(raw)
    if magic!=MAGIC or new!=old+1 or page>=((root/'store').stat().st_size//PAGE):raise ValueError('journal header')
    return old,new,page,raw[FMT.size:-32]
def recover(root,cut=''):
    if not (root/'redo').exists():return
    old,new,page,data=parse(root); e=epoch(root)
    if e not in (old,new):raise ValueError('journal epoch mismatch')
    # Same after-image is safe to write again, including after epoch publication.
    with (root/'store').open('r+b',buffering=0) as f:
        f.seek(page*PAGE); f.write(data[:PAGE//2]);die('half-page',cut)
        f.write(data[PAGE//2:]);die('full-page',cut);os.fsync(f.fileno());die('data-sync',cut)
    atomic(root,'epoch',struct.pack('<Q',new),cut,'epoch')
    (root/'redo').unlink();die('unlink',cut);dirsync(root);die('unlink-sync',cut)
def transaction(root,page,cut=''):
    if (root/'redo').exists():raise ValueError('recover first')
    e=epoch(root)
    with (root/'store').open('rb') as f:f.seek(page*PAGE); data=f.read(PAGE)
    assert len(data)==PAGE
    after=bytes(b^255 for b in data)
    atomic(root,'redo',record(e,page,after),cut,'redo')
    recover(root,cut)
def setup(root):
    initial=bytes((i*31+i//7)%256 for i in range(PAGE*3));(root/'store').write_bytes(initial);atomic(root,'epoch',struct.pack('<Q',0));return initial
def expected(initial):return initial[:PAGE]+bytes(x^255 for x in initial[PAGE:2*PAGE])+initial[2*PAGE:]
def child(root,op,point):
    pid=os.fork()
    if pid==0:
        transaction(root,1,point) if op=='tx' else recover(root,point)
        os._exit(0)
    _,status=os.waitpid(pid,0);assert os.waitstatus_to_exitcode(status)==91,(op,point,status)
def test(base):
    before=['redo-write','redo-sync'];after=['redo-rename','redo-dirsync','half-page','full-page','data-sync','epoch-write','epoch-sync','epoch-rename','epoch-dirsync','unlink','unlink-sync']
    for point in before+after:
        with tempfile.TemporaryDirectory(dir=base) as tmp:
            root=pathlib.Path(tmp); initial=setup(root);child(root,'tx',point);recover(root);recover(root)
            assert (root/'store').read_bytes()==(initial if point in before else expected(initial));assert epoch(root)==(0 if point in before else 1)
    repeat=['half-page','full-page','data-sync','epoch-write','epoch-sync','epoch-rename','epoch-dirsync','unlink','unlink-sync']
    for point in repeat:
        with tempfile.TemporaryDirectory(dir=base) as tmp:
            root=pathlib.Path(tmp);initial=setup(root);child(root,'tx','half-page');child(root,'recover',point);recover(root);recover(root);assert (root/'store').read_bytes()==expected(initial) and epoch(root)==1
    for corruption in ['digest','length','magic','epoch','page']:
        with tempfile.TemporaryDirectory(dir=base) as tmp:
            root=pathlib.Path(tmp);initial=setup(root);r=bytearray(record(0,1,b'x'*PAGE));
            if corruption=='digest':r[-1]^=1
            elif corruption=='length':r.pop()
            else:
                if corruption=='magic':r[0]^=1
                if corruption=='epoch':r[:FMT.size]=FMT.pack(MAGIC,2,3,1)
                if corruption=='page':r[:FMT.size]=FMT.pack(MAGIC,0,1,3)
                r[-32:]=hashlib.sha256(r[:-32]).digest()
            (root/'redo').write_bytes(r)
            try:recover(root);raise AssertionError('accepted corrupt journal')
            except ValueError:pass
            assert (root/'store').read_bytes()==initial and epoch(root)==0
    print(f'{base}: {len(before+after)} transaction interruptions, {len(repeat)} repeated recovery interruptions, 5 rejection cases PASS; journal {FMT.size+PAGE+32} bytes')
if __name__=='__main__':
    if len(sys.argv)>1:
        op,root,cut=sys.argv[1:];root=pathlib.Path(root);transaction(root,1,cut) if op=='tx' else recover(root,cut)
    else:
        test('/mnt/data');test('/dev/shm')
