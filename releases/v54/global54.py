"""Bounded multi-shard router for existing V53/V54 Session workers.
Single cooperative owner. Single-shard atomic writes only; no snapshot or
cross-shard transaction claim. Never derives values from a corpus generator.
"""
from bisect import bisect_right
from collections import OrderedDict
import fcntl, itertools, json, os, pathlib, stat
from session54 import Session, HDR, BASE_MAGIC, BATCH, read_bounded

GROUP_BITS = 4194304
MAX_SHARDS = 256
MAX_MANIFEST = 256 * 1024
MAX_READS = 65536

class GlobalSession:
    def __init__(self, manifest, worker, max_open=2):
        if type(max_open) is not int or not 1 <= max_open <= 4:
            raise ValueError('max_open')
        self.manifest = pathlib.Path(manifest).resolve(strict=True)
        self.worker = pathlib.Path(worker).resolve(strict=True)
        self.limit = max_open
        self.active = OrderedDict()
        self.opens = self.evictions = self.peak_open = 0
        self.lock = None
        self.shards = []
        self.starts = []
        self.bits = 0
        try:
            self.lock = os.open(str(self.manifest)+'.global-lock', os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW, 0o600)
            fcntl.flock(self.lock, fcntl.LOCK_EX|fcntl.LOCK_NB)
            raw = read_bounded(self.manifest, MAX_MANIFEST)
            obj = json.loads(raw)
            if not isinstance(obj, dict) or set(obj) != {'schema','shards'} or type(obj['schema']) is not int or obj['schema'] != 1:
                raise ValueError('manifest schema')
            items = obj['shards']
            if not isinstance(items, list) or not 1 <= len(items) <= MAX_SHARDS:
                raise ValueError('shard count')
            seen = set()
            paths = set()
            for item in items:
                if not isinstance(item,dict) or set(item) != {'first','groups','path'}:
                    raise ValueError('shard schema')
                first, groups, path = item['first'],item['groups'],item['path']
                if type(first) is not int or first*GROUP_BITS != self.bits or type(groups) is not int or not 1 <= groups <= 8000 or not isinstance(path,str) or not path:
                    raise ValueError('shard range')
                p = pathlib.Path(path)
                if not p.is_absolute(): p = self.manifest.parent / p
                p = p.resolve(strict=True)
                fd = os.open(p, os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK)
                try:
                    st = os.fstat(fd)
                    if not stat.S_ISREG(st.st_mode): raise ValueError('not regular base')
                    raw = os.pread(fd,HDR.size,0)
                    if len(raw)!=HDR.size: raise ValueError('short header')
                    magic,bits,block,n = HDR.unpack(raw)
                    if magic not in BASE_MAGIC or bits != groups*GROUP_BITS or block != 4096 or n != bits//32768:
                        raise ValueError('header mismatch')
                    ident = (st.st_dev,st.st_ino,st.st_size,bits,st.st_mtime_ns,st.st_ctime_ns)
                    if ident[:2] in seen: raise ValueError('duplicate backing')
                    seen.add(ident[:2])
                    side=pathlib.Path(str(p)+'.pool')
                    ss=side.stat(follow_symlinks=False)
                    if not stat.S_ISREG(ss.st_mode) or (ss.st_dev,ss.st_ino) in seen: raise ValueError('duplicate or invalid pool')
                    seen.add((ss.st_dev,ss.st_ino))
                    names={p,side,pathlib.Path(str(p)+'.redo'),pathlib.Path(str(p)+'.session-lock')}
                    if paths & names: raise ValueError('backing path collision')
                    paths |= names
                finally: os.close(fd)
                self.starts.append(self.bits)
                self.shards.append((p, bits, ident))
                self.bits += bits
        except BaseException:
            self.close(); raise
    def close(self):
        while self.active:
            _,s=self.active.popitem(last=False);s.close()
        if self.lock is not None: os.close(self.lock);self.lock=None
    def __enter__(self): return self
    def __exit__(self,*args): self.close()
    def route(self,bit):
        if self.lock is None: raise RuntimeError('closed global session')
        if type(bit) is not int or not 0 <= bit < self.bits: raise ValueError('global bit address')
        i=bisect_right(self.starts,bit)-1
        return i,bit-self.starts[i]
    def _memory_guard(self,bits):
        cg=pathlib.Path('/sys/fs/cgroup')
        if (cg/'memory.max').exists():
            lim=(cg/'memory.max').read_text().strip()
            # E16 in-memory index even for E8, plus conservative worker allowance.
            need=bits//32768*16+(32<<20)+(512<<20)
            if lim!='max' and int(lim)-int((cg/'memory.current').read_text()) < need:
                raise RuntimeError('session memory reserve')
    def _session(self,i):
        if i in self.active:
            s=self.active[i];s.check_base();self.active.move_to_end(i);return s
        if len(self.active)==self.limit:
            _,s=self.active.popitem(last=False);s.close();self.evictions+=1
        p,bits,ident=self.shards[i]
        st=p.stat()
        if (st.st_dev,st.st_ino,st.st_size,bits,st.st_mtime_ns,st.st_ctime_ns)!=ident: raise ValueError('shard changed')
        self._memory_guard(bits)
        s=Session(p,self.worker)
        if s.bits!=bits or s.identity!=ident:
            s.close();raise ValueError('shard identity changed')
        self.active[i]=s;self.opens+=1;self.peak_open=max(self.peak_open,len(self.active));return s
    def read(self,bit):
        i,b=self.route(bit);return self._session(i).read(b)
    def read_many(self,addresses):
        a=list(itertools.islice(addresses,MAX_READS+1))
        if len(a)>MAX_READS: raise ValueError('read batch limit')
        batches={}
        for pos,bit in enumerate(a):
            i,b=self.route(bit);batches.setdefault(i,[]).append((b,pos))
        result=[None]*len(a)
        for i,batch in batches.items():
            s=self._session(i);word=-1;value=0
            for b,pos in sorted(batch):
                if b//64!=word:word=b//64;value=s.word(word)
                result[pos]=(value>>(b%64))&1
        return result
    def flip(self,addresses,wanted=''):
        a=list(itertools.islice(addresses,BATCH+1))
        if not 1<=len(a)<=BATCH: raise ValueError('flip batch limit')
        routed=[self.route(b) for b in a]
        i=routed[0][0]
        if any(j!=i for j,_ in routed): raise ValueError('cross-shard atomic flip unsupported')
        self._session(i).flip([b for _,b in routed],wanted)
