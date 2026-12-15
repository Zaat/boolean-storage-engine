"""Wire-compatible bounded native patch decoder; Python reference fallback."""
import ctypes as C, os, pathlib
import patch54 as ref
LIB=pathlib.Path(__file__).with_name('replay55.so')
lib=C.CDLL(str(LIB)) if LIB.exists() and os.getenv('INV_NATIVE_DECODE','1')!='0' else None
if lib:
    lib.replay55_spans.argtypes=[C.c_char_p,C.c_size_t,C.c_size_t,C.c_size_t,C.c_char_p,C.c_size_t,C.c_uint,C.c_void_p,C.c_void_p,C.POINTER(C.c_size_t)]
    lib.replay55_spans.restype=C.c_int

def decode(raw,reader):
    if lib is None:return ref.decode(raw,reader)
    if len(raw)<ref.HDR.size+32 or len(raw)>ref.MAX_JOURNAL or ref.digest(memoryview(raw)[:-32])!=raw[-32:]:raise ValueError('patch checksum')
    magic,n,count=ref.HDR.unpack_from(raw);end=len(raw)-32;pos=ref.HDR.size
    if magic!=ref.MAGIC or not 32<=n<=ref.MAX_META or not 1<=count<=ref.MAX_RECORDS or pos+n>end:raise ValueError('patch header')
    j=ref.unwrap(raw[pos:pos+n]);pos+=n
    if not isinstance(j,dict) or 'writes' in j or j.get('phase') not in ('base','arena'):raise ValueError('patch metadata')
    j['writes']=[]
    for _ in range(count):
        if pos+ref.REC.size>end:raise ValueError('patch record header')
        o,n,kind,k=ref.REC.unpack_from(raw,pos);pos+=ref.REC.size
        if not 0<n<=ref.MAX_IMAGE or kind not in (0,1):raise ValueError('patch record geometry')
        if kind==0:
            if k or pos+2*n>end:raise ValueError('full image length')
            b,a=raw[pos:pos+n],raw[pos+n:pos+2*n];pos+=2*n
        else:
            if k>min(n,ref.MAX_SPANS) or pos+64>end:raise ValueError('patch count/hash')
            bh,ah=raw[pos:pos+32],raw[pos+32:pos+64];pos+=64
            cur=reader(j['phase'],o,n)
            if len(cur)!=n:raise ValueError('patch backing length')
            bbuf,abuf=C.create_string_buffer(n),C.create_string_buffer(n);nxt=C.c_size_t()
            if not lib.replay55_spans(raw,len(raw),pos,end,cur,n,k,bbuf,abuf,C.byref(nxt)):raise ValueError('invalid patch spans')
            pos=nxt.value;b,a=bbuf.raw,abuf.raw
            if ref.digest(b)!=bh or ref.digest(a)!=ah:raise ValueError('patch image hash')
        j['writes'].append([o,b,a])
    if pos!=end:raise ValueError('patch trailing bytes')
    return j
