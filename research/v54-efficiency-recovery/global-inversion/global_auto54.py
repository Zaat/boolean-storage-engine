"""Global router for adopted packed stores, not the old immutable-base API.
Single cooperative owner; cross-shard mutation batches fail before any writes.
"""
import pathlib, os, stat, fcntl, json, itertools
from collections import OrderedDict
from global54 import GlobalSession, GROUP_BITS, MAX_SHARDS, MAX_MANIFEST
from session54 import HDR, BASE_MAGIC, BATCH, read_bounded
from packed54 import identity
from auto54 import Store

class GlobalAuto(GlobalSession):
    def __init__(self, manifest, worker, max_open=2, **policy):
        if type(max_open)!=int or not 1<=max_open<=4: raise ValueError('max_open')
        self.manifest=pathlib.Path(manifest).resolve(strict=True)
        self.worker=pathlib.Path(worker).resolve(strict=True)
        self.limit=max_open; self.policy=policy; self.active=OrderedDict()
        self.opens=self.evictions=self.peak_open=0; self.lock=None
        self.shards=[]; self.starts=[]; self.bits=0
        try:
            self.lock=os.open(str(self.manifest)+'.global-lock',os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW,0o600)
            fcntl.flock(self.lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            if pathlib.Path(str(self.manifest)+'.inversion').exists():raise ValueError('global inversion pending')
            obj=json.loads(read_bounded(self.manifest,MAX_MANIFEST))
            if not isinstance(obj,dict) or set(obj)!={'schema','shards'} or type(obj['schema'])!=int or obj['schema']!=2: raise ValueError('packed manifest schema')
            if not isinstance(obj['shards'],list) or not 1<=len(obj['shards'])<=MAX_SHARDS: raise ValueError('shard count')
            seen=set()
            for item in obj['shards']:
                if not isinstance(item,dict) or set(item)!={'first','groups','root'}: raise ValueError('shard schema')
                first,groups,root=item['first'],item['groups'],item['root']
                if type(first)!=int or first*GROUP_BITS!=self.bits or type(groups)!=int or not 1<=groups<=8000 or not isinstance(root,str) or not root: raise ValueError('shard range')
                r=(self.manifest.parent/root).resolve(strict=True)
                if (r/'global-inversion').exists() or (r/'inversion').exists() or (r/'inversion-redo').exists():raise ValueError('physical inversion pending')
                ids=[]
                for name in ('base','arena','base.pool','directory'):
                    st=(r/name).stat(follow_symlinks=False); ident=(st.st_dev,st.st_ino)
                    if not stat.S_ISREG(st.st_mode) or ident in seen: raise ValueError('duplicate or invalid backing')
                    seen.add(ident); ids.append(ident)
                fd=os.open(r/'base',os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK)
                try:
                    st=os.fstat(fd); magic,bits,block,n=HDR.unpack(os.pread(fd,HDR.size,0))
                    if (st.st_dev,st.st_ino)!=ids[0] or magic not in BASE_MAGIC or bits!=groups*GROUP_BITS or block!=4096 or n!=bits//32768: raise ValueError('header mismatch')
                    ident=identity(st)
                finally: os.close(fd)
                self.starts.append(self.bits); self.shards.append((r,bits,ident,ids[1])); self.bits+=bits
        except BaseException: self.close(); raise

    def _session(self,i):
        if i in self.active:
            s=self.active[i]; s.check_identity(); self.active.move_to_end(i); return s
        if len(self.active)==self.limit:
            _,s=self.active.popitem(last=False); s.close(); self.evictions+=1
        r,bits,ident,arena=self.shards[i]
        self._memory_guard(bits)
        s=Store(r,self.worker,**self.policy)
        if s.bits!=bits or s.id!=ident or tuple(s.arena_id())!=arena:
            s.close(); raise ValueError('shard identity changed')
        self.active[i]=s; self.opens+=1; self.peak_open=max(self.peak_open,len(self.active)); return s

    def flip(self,addresses,wanted='',maintenance_cut=''):
        a=list(itertools.islice(addresses,BATCH+1))
        if not 1<=len(a)<=BATCH: raise ValueError('flip batch limit')
        routed=[self.route(b) for b in a]; i=routed[0][0]
        if any(j!=i for j,_ in routed): raise ValueError('cross-shard atomic flip unsupported')
        return self._session(i).flip([b for _,b in routed],wanted,maintenance_cut)
