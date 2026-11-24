import numpy as np, zlib, math, time, json
W=131072
U=np.uint64

def mix(x):
    x=x+U(0x9e3779b97f4a7c15);x=(x^(x>>U(30)))*U(0xbf58476d1ce4e5b9);x=(x^(x>>U(27)))*U(0x94d049bb133111eb);return x^(x>>U(31))
def orig(i):
    x=mix(i);return np.where((x&U(3))==0,np.where((x&U(4))!=0,U(2**64-1),U(0)),x)
def pack(v): return np.packbits(v,bitorder='little').tobytes()
def unpack(b,n): return np.unpackbits(np.frombuffer(b,dtype=np.uint8),bitorder='little')[:n]
def encode(a):
    mask=(a!=0)&(a!=U(2**64-1)); lit=a[mask];signs=pack(a[~mask]!=0);mb=pack(mask);mz=zlib.compress(mb,1);mc=min((mb,mz),key=len); low=(lit&U(3)).astype(np.uint8);n=len(lit);v7=16+((len(mb)+len(signs)+7)//8)*8+n*8;v7=min(v7,16+a.nbytes)
    # Data-driven alphabet selection; all four symbols triggers full literal fallback.
    alph=np.unique(low); mode='raw_literals'; payload=lit.tobytes();extra=b''
    if n and len(alph)<=3:
        alphabet=np.array(list(alph)+[x for x in range(4) if x not in alph][:3-len(alph)],dtype=np.uint8)
        lut=np.zeros(4,dtype=np.uint8);lut[alphabet]=np.arange(3,dtype=np.uint8);digits=lut[low]; padded=np.pad(digits,(0,(-n)%5));tern=(padded.reshape(-1,5)*np.array([1,3,9,27,81],dtype=np.uint16)).sum(axis=1).astype(np.uint8).tobytes(); hi=(lit>>U(2)).astype('<u8').view(np.uint8).reshape(-1,8);lo7=hi[:,:7].copy().tobytes();hi6=pack(((hi[:,7,None]>>np.arange(6,dtype=np.uint8))&1).ravel());new=lo7+hi6+tern
        if len(new)+3<len(payload):mode='ternary';payload=new;extra=alphabet.tobytes()
    size=32+len(mc)+len(signs)+len(payload)+len(extra)
    if size>=a.nbytes+32:return ('raw',a.tobytes(),v7,a.nbytes+32)
    return ((mode,mc,mc is mz,signs,payload,extra,n),None,v7,size)
def decode(e):
    obj,raw,_,_=e
    if obj=='raw':return np.frombuffer(raw,dtype='<u8')
    mode,mc,compressed,signs,payload,extra,n=obj; mask=unpack(zlib.decompress(mc) if compressed else mc,W).astype(bool);a=np.empty(W,dtype='<u8');a[~mask]=np.where(unpack(signs,W-n),U(2**64-1),U(0))
    if mode=='raw_literals':lit=np.frombuffer(payload,dtype='<u8')
    else:
        k=(6*n+7)//8;hi=np.zeros((n,8),dtype=np.uint8);hi[:,:7]=np.frombuffer(payload[:7*n],dtype=np.uint8).reshape(-1,7);hi[:,7]=(unpack(payload[7*n:7*n+k],6*n).reshape(-1,6)* (1<<np.arange(6,dtype=np.uint8))).sum(axis=1);tern=np.frombuffer(payload[7*n+k:],dtype=np.uint8).astype(np.uint16);digits=((tern[:,None]//np.array([1,3,9,27,81],dtype=np.uint16))%3).ravel()[:n];lit=(hi.view('<u8').ravel()<<U(2))|np.frombuffer(extra,dtype=np.uint8)[digits].astype(U)
    a[mask]=lit;return a
for label in ['benchmark','inverted','unrestricted']:
    total=old=0;err=0;start=time.monotonic(); modes={}
    for j in range(32):
        i=np.arange(j*W,(j+1)*W,dtype=U);a=orig(i) if label!='unrestricted' else mix(i);a=~a if label=='inverted' else a;e=encode(a);old+=e[2];total+=e[3];m=e[0] if isinstance(e[0],str) else e[0][0];modes[m]=modes.get(m,0)+1;err+=int(not np.array_equal(a,decode(e)))
    print(json.dumps(dict(distribution=label,logical_bytes=32*W*8,v7_bytes=old,entropy_bytes=total,savings_pct=(1-total/old)*100,seconds=time.monotonic()-start,modes=modes,errors=err)),flush=True)
