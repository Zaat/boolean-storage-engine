"""Experimental wire-compatible acceleration; V54 decoder unchanged."""
import ctypes as C, pathlib, os
import patch54 as ref
LIB=pathlib.Path(__file__).with_name('span55.so')
lib=C.CDLL(str(LIB)) if LIB.exists() and os.getenv('INV_NATIVE_SPAN','1')!='0' else None
if lib:
    lib.span55.argtypes=[C.c_char_p,C.c_char_p,C.c_size_t,C.POINTER(C.c_uint32),C.c_size_t]
    lib.span55.restype=C.c_int

def spans(b,a):
    if not lib:return ref.spans(b,a)
    if len(b)!=len(a) or not 0<len(b)<=ref.MAX_IMAGE:raise ValueError('span geometry')
    buf=(C.c_uint32*(2*ref.MAX_SPANS))()
    k=lib.span55(b,a,len(b),buf,ref.MAX_SPANS)
    if k==-1:return None
    if not 0<=k<=ref.MAX_SPANS:raise ValueError('native span result')
    return [(buf[2*i],buf[2*i+1]) for i in range(k)]

def encode(j):
    meta=ref.wrap({k:v for k,v in j.items() if k!='writes'})
    if not 32<=len(meta)<=ref.MAX_META or not 1<=len(j['writes'])<=ref.MAX_RECORDS:raise ValueError('patch metadata bounds')
    body=bytearray(ref.HDR.pack(ref.MAGIC,len(meta),len(j['writes'])));body.extend(meta)
    for o,b,a in j['writes']:
        n=len(b)
        if not 0<n<=ref.MAX_IMAGE or n!=len(a):raise ValueError('image length')
        ss=spans(b,a)
        if ss is None or 64+sum(ref.SPAN.size+2*(hi-lo) for lo,hi in ss)>=2*n:
            body.extend(ref.REC.pack(o,n,0,0));body.extend(b);body.extend(a)
        else:
            body.extend(ref.REC.pack(o,n,1,len(ss)));body.extend(ref.digest(b));body.extend(ref.digest(a))
            for lo,hi in ss:
                body.extend(ref.SPAN.pack(lo,hi-lo));body.extend(b[lo:hi]);body.extend(a[lo:hi])
    body.extend(ref.digest(body));return bytes(body)

decode=ref.decode
