"""Optional native journal validation. Identical bounded Python fallback."""
import ctypes,pathlib,struct,os
LIB=pathlib.Path(__file__).with_name('replay54.so')
lib=ctypes.CDLL(str(LIB)) if LIB.exists() and os.getenv('INV_NATIVE_REPLAY','1')!='0' else None
if lib:
    lib.inv54_span_v2.argtypes=[ctypes.c_char_p,ctypes.c_size_t,ctypes.c_uint,ctypes.c_uint64,ctypes.c_uint64,ctypes.c_uint]
    lib.inv54_span_v2.restype=ctypes.c_int
    lib.inv54_torn.argtypes=[ctypes.c_char_p]*3+[ctypes.c_size_t]
    lib.inv54_torn.restype=ctypes.c_int

def span(index,width,off,length,maxmode=None):
    if maxmode is None:maxmode=5 if width==8 else 4
    if maxmode not in ((5,6,7) if width==8 else (4,)):return False
    if width not in (8,16) or not 0<len(index)<=4096*width or len(index)%width or not 0<length<=4<<20 or not 0<=off<=(1<<64)-1-length:return False
    if lib:return bool(lib.inv54_span_v2(index,len(index),width,off,length,maxmode))
    at=off
    for k in range(0,len(index),width):
        if width==8:
            pos,meta=struct.unpack_from('<II',index,k);n=meta&8191;cap=((meta>>13)&1023)*8;mode=(meta>>23)&7
            if meta>>26:return False
        else:
            pos,meta,cap=struct.unpack_from('<QII',index,k);n=meta&0xffffff;mode=meta>>24
        if pos!=at or not 0<n<=cap<=4112 or cap%8 or mode>maxmode:return False
        at+=cap
        if at>off+length:return False
    return at==off+length

def samebytes(actual,before,after):
    if not len(actual)==len(before)==len(after)<=4<<20:return False
    if actual==before or actual==after:return True
    if lib:return bool(lib.inv54_torn(actual,before,after,len(actual)))
    return all(c==x or c==y for c,x,y in zip(actual,before,after))
