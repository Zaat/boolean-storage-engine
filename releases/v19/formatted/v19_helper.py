from v17_compressed import *
class NativeStore:
    def __init__(self,path,nbytes,create,cap):
        os.environ['V9_ENTROPY']='1';self.n=nbytes;self.path=path;self.cap=cap;self.db=self
        l=self.l=C.CDLL(str(Path(__file__).with_name('v19_native.so')))
        P=C.c_void_p;Q=C.c_uint64;Z=C.c_size_t;I=C.c_int
        l.v19_open.argtypes=[C.c_char_p,Q,I,Z];l.v19_open.restype=P
        for name,types in [('put',[P,Q,P,Z]),('read',[P,Q,P,Z]),('bits',[P,I,P,Z,P]),('sync',[P]),('resize',[P,Z]),('tier',[P,Q]),('info',[P,P]),('close',[P])]:
            f=getattr(l,'v19_'+name);f.argtypes=types;f.restype=None
        self.s=l.v19_open(os.fsencode(path),nbytes,create,cap)
        if not self.s:raise ValueError('invalid size')
    def put(self,o,b):self.l.v19_put(self.s,o,bytes(b),len(b))
    def read(self,o,n):
        a=C.create_string_buffer(n);self.l.v19_read(self.s,o,a,n);return a.raw
    def bits(self,op,ix):
        a=(C.c_uint64*len(ix))(*ix);b=C.create_string_buffer(len(ix));self.l.v19_bits(self.s,op==FLIP,a,len(ix),b);return b.raw if op==GET else U64.pack(len(ix))
    def sync(self):self.l.v19_sync(self.s)
    def resize(self,cap):self.cap=cap;self.l.v19_resize(self.s,cap);self.sync()
    def tier(self,pages):self.l.v19_tier(self.s,pages)
    def info(self):
        a=(C.c_uint64*14)();self.l.v19_info(self.s,a);return dict(zip('allocated ram_bytes ram_pages cache_capacity hits misses flushes traffic reused compactions direct fallback index_bytes cache_resident'.split(),a))|dict(bytes=self.n,**resources(str(Path(self.path).parent)))
    def close(self):self.l.v19_close(self.s)
if __name__=='__main__':
    import v17_compressed as mod
    mod.Store=NativeStore
    p=argparse.ArgumentParser();p.add_argument('path');p.add_argument('bytes',type=int);p.add_argument('--create',action='store_true');p.add_argument('--cache-mib',type=int,default=4);a=p.parse_args();mod.serve(a.path,a.bytes,a.create,a.cache_mib*1024**2)
