"""FFT autocorrelation detects near-periodic blocks. Store majority template
and varint bit exceptions; decoder uses only stored bytes, not FFT or seed."""
import struct
import zlib
import numpy as np
from fourier_codec_probe import BLOCK, cost


def varint(value):
    b = bytearray()
    while value >= 128:
        b.append((value & 127) | 128)
        value >>= 7
    b.append(value)
    return b


def encode(raw):
    bits = np.unpackbits(raw, bitorder='little')
    n = len(bits)
    x = bits.astype(np.float64) * 2 - 1
    corr = np.fft.irfft(abs(np.fft.rfft(x))**2, n=n)
    # Limit candidates to divisors of a power-of-two block. No known period input.
    candidates = [1 << k for k in range(n.bit_length()-1) if corr[1 << k] >= .95*n]
    best = b'\x00' + raw.tobytes()
    selected = n
    for period in candidates:
        template = (bits.reshape(-1,period).sum(axis=0)*2 > n//period).astype(np.uint8)
        pred = np.tile(template, n//period)
        exc = np.flatnonzero(bits ^ pred)
        data = bytearray(b'\x01' + struct.pack('<II', period,len(exc)))
        data.extend(np.packbits(template,bitorder='little'))
        prev = -1
        for i in exc:
            data.extend(varint(int(i)-prev));prev=int(i)
        if len(data)<len(best):
            best = bytes(data);selected=period
    return best,selected


def decode(data):
    if data[0]==0:
        return data[1:]
    p,n=struct.unpack_from('<II',data,1)
    end=9+(p+7)//8
    template=np.unpackbits(np.frombuffer(data[9:end],np.uint8),bitorder='little')[:p]
    bits=np.tile(template,BLOCK*8//p)
    pos=-1
    for _ in range(n):
        v=shift=0
        while True:
            c=data[end];end+=1;v|=(c&127)<<shift
            if c<128:break
            shift+=7
        pos+=v;bits[pos]^=1
    assert end==len(data)
    return np.packbits(bits,bitorder='little').tobytes()

if __name__=='__main__':
    rng=np.random.default_rng(20261124)
    for noise in (0.,.0001,.001,.01,.05):
        total=zipbytes=0;selected=[]
        for _ in range(16):
            template=rng.integers(0,2,4096,dtype=np.uint8)
            bits=np.tile(template,64)^(rng.random(BLOCK*8)<noise).astype(np.uint8)
            raw=np.packbits(bits,bitorder='little')
            enc,p=encode(raw);assert decode(enc)==raw.tobytes()
            total+=cost(len(enc));selected.append(p)
            z=zlib.compress(raw.tobytes(),9);assert zlib.decompress(z)==raw.tobytes();zipbytes+=cost(1+min(len(z),BLOCK))
        print(f'noise={noise:.5f} blocks=16 period_detected={selected.count(4096)} adaptive_pct={100*total/(16*BLOCK):.6f} deflate_pct={100*zipbytes/(16*BLOCK):.6f} errors=0')
