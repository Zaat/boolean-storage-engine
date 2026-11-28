"""Experimental sparse redo records, reconstructed from stored before/after bytes.
Both complete image hashes are checked; unchanged data is not stored twice.
No authentication or external-writer support. Full binary fallback per record.
"""
import re, struct
from session54 import digest
from relocate import wrap,unwrap
MAGIC=b'INV54P01'
HDR=struct.Struct('<8sII')
REC=struct.Struct('<QIII') # file offset, image length, kind, count
SPAN=struct.Struct('<II')
MAX_IMAGE=4<<20
MAX_META=2<<20
MAX_JOURNAL=16<<20
MAX_RECORDS=64
MAX_SPANS=65536
NONZERO=re.compile(rb'[^\x00]+')

def spans(b,a):
    xor=(int.from_bytes(b,'little')^int.from_bytes(a,'little')).to_bytes(len(b),'little')
    out=[]
    for m in NONZERO.finditer(xor):
        lo,hi=m.span()
        if out and lo-out[-1][1]<=4:out[-1]=(out[-1][0],hi)
        else:
            if len(out)>=MAX_SPANS:return None
            out.append((lo,hi))
    return out

def encode(j):
    meta=wrap({k:v for k,v in j.items() if k!='writes'})
    if not 32<=len(meta)<=MAX_META or not 1<=len(j['writes'])<=MAX_RECORDS:raise ValueError('patch metadata bounds')
    body=bytearray(HDR.pack(MAGIC,len(meta),len(j['writes'])));body.extend(meta)
    for o,b,a in j['writes']:
        n=len(b)
        if not 0<n<=MAX_IMAGE or n!=len(a):raise ValueError('image length')
        ss=spans(b,a)
        # Avoid metadata overhead for tiny or dense changes.
        if ss is None or 64+sum(SPAN.size+2*(hi-lo) for lo,hi in ss)>=2*n:
            body.extend(REC.pack(o,n,0,0));body.extend(b);body.extend(a)
        else:
            body.extend(REC.pack(o,n,1,len(ss)));body.extend(digest(b));body.extend(digest(a))
            for lo,hi in ss:
                body.extend(SPAN.pack(lo,hi-lo));body.extend(b[lo:hi]);body.extend(a[lo:hi])
    body.extend(digest(body));return bytes(body)

def decode(raw,reader):
    if len(raw)<HDR.size+32 or len(raw)>MAX_JOURNAL or digest(memoryview(raw)[:-32])!=raw[-32:]:raise ValueError('patch checksum')
    magic,n,count=HDR.unpack_from(raw);end=len(raw)-32;pos=HDR.size
    if magic!=MAGIC or not 32<=n<=MAX_META or not 1<=count<=MAX_RECORDS or pos+n>end:raise ValueError('patch header')
    j=unwrap(raw[pos:pos+n]);pos+=n
    if not isinstance(j,dict) or 'writes' in j or j.get('phase') not in ('base','arena'):raise ValueError('patch metadata')
    j['writes']=[]
    for _ in range(count):
        if pos+REC.size>end:raise ValueError('patch record header')
        o,n,kind,k=REC.unpack_from(raw,pos);pos+=REC.size
        if not 0<n<=MAX_IMAGE or kind not in (0,1):raise ValueError('patch record geometry')
        if kind==0:
            if k or pos+2*n>end:raise ValueError('full image length')
            b,a=raw[pos:pos+n],raw[pos+n:pos+2*n];pos+=2*n
        else:
            if k>min(n,MAX_SPANS) or pos+64>end:raise ValueError('patch count/hash')
            bh,ah=raw[pos:pos+32],raw[pos+32:pos+64];pos+=64
            current=reader(j['phase'],o,n)
            if len(current)!=n:raise ValueError('patch backing length')
            b,a=bytearray(current),bytearray(current);last=0
            for _ in range(k):
                if pos+SPAN.size>end:raise ValueError('patch span header')
                lo,z=SPAN.unpack_from(raw,pos);pos+=SPAN.size
                if lo<last or not 0<z<=n-lo or pos+2*z>end:raise ValueError('patch span bounds')
                hi=lo+z;old,new=raw[pos:pos+z],raw[pos+z:pos+2*z];pos+=2*z
                actual=current[lo:hi]
                if actual!=old and actual!=new and not all(c==x or c==y for c,x,y in zip(actual,old,new)):raise ValueError('patch unexpected byte')
                b[lo:hi]=old;a[lo:hi]=new;last=hi
            if digest(b)!=bh or digest(a)!=ah:raise ValueError('patch image hash')
            b,a=bytes(b),bytes(a)
        j['writes'].append([o,b,a])
    if pos!=end:raise ValueError('patch trailing bytes')
    return j
