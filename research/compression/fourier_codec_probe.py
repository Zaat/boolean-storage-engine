"""Block-local spectral predictor with exact XOR corrections; same-platform
research only. No lossy storage and no full-store FFT."""
import bz2, lzma, struct, time, zlib
import numpy as np
import brotli
import lz4.block
from group_dedup_probe import original

BLOCK = 32768
PAGES = 16
FFT_PAGES = 4
KS = (8, 64, 256, 1024)


def cost(n):
    return ((n + 7) // 8) * 8 + 8


def predict(header, n):
    k = struct.unpack_from('<I', header)[0]
    coeff = np.frombuffer(header, dtype='<i4', count=k * 3, offset=4).reshape(-1, 3)
    spec = np.zeros(n // 2 + 1, np.complex128)
    spec[coeff[:, 0]] = (coeff[:, 1] + 1j * coeff[:, 2]) / 256
    return np.packbits(np.fft.irfft(spec, n=n) > 0, bitorder='little')


def fft_trial(raw):
    bits = np.unpackbits(raw, bitorder='little')
    n = len(bits)
    sig = bits.astype(np.float64) * 2 - 1
    spec = np.fft.rfft(sig)
    power = np.abs(spec)**2
    power[1:-1] *= 2
    ac = power.copy()
    ac[0] = 0
    top = np.argpartition(ac, -64)[-64:]
    concentration = 100 * ac[top].sum() / ac.sum() if ac.sum() else 100.
    corr = np.fft.irfft(np.abs(spec)**2, n=n)
    period = n
    for p in np.flatnonzero(corr[1:] >= n - .01) + 1:
        if n % p == 0 and np.array_equal(bits, np.tile(bits[:p], n // p)):
            period = int(p)
            break
    if period < n:
        stored = np.packbits(bits[:period], bitorder='little')
        assert np.array_equal(bits, np.tile(np.unpackbits(stored, bitorder='little')[:period], n // period))
    pcost = cost(5 + (period + 7) // 8)
    results = {}
    for k in KS:
        ix = np.argpartition(power, -k)[-k:]
        coeff = np.column_stack((ix, np.rint(spec[ix].real * 256), np.rint(spec[ix].imag * 256))).astype('<i4')
        header = struct.pack('<I', k) + coeff.tobytes()
        residual = raw ^ predict(header, n)
        packed = header + zlib.compress(residual.tobytes(), 9)
        decoded = predict(packed, n) ^ np.frombuffer(zlib.decompress(packed[len(header):]), np.uint8)
        assert np.array_equal(raw, decoded)
        results[k] = (cost(1 + len(packed)), np.unpackbits(residual).sum())
    return concentration, period, pcost, results


CODECS = {'deflate9': (lambda x:zlib.compress(x,9), zlib.decompress),
          'bzip2': (bz2.compress, bz2.decompress),
          'lzma6': (lzma.compress, lzma.decompress),
          'brotli9': (lambda x:brotli.compress(x,quality=9), brotli.decompress),
          'lz4hc': (lambda x:lz4.block.compress(x,mode='high_compression',compression=12), lz4.block.decompress)}

if __name__ == '__main__':
    rng = np.random.default_rng(31031)
    original_data = original()[:PAGES*BLOCK].reshape(PAGES,BLOCK)
    random = rng.integers(0,256,(PAGES,BLOCK),dtype=np.uint8)
    sparse = np.packbits(rng.random((PAGES,BLOCK*8)) < .001,axis=1,bitorder='little')
    runs = np.tile(np.r_[np.zeros(1024,np.uint8),np.full(1024,255,np.uint8)],(PAGES,16))
    repeat = np.tile(random[:,:512],(1,64))
    uniform = np.zeros((PAGES,BLOCK),np.uint8); uniform[1::2]=255
    print(f'block_bytes={BLOCK} raw_codec_blocks_per_distribution={PAGES} fft_blocks_per_distribution={FFT_PAGES}',flush=True)
    for kind, data in [('unchanged',original_data),('random',random),('sparse',sparse),('runs',runs),('repeat64',repeat),('uniform',uniform)]:
        totals={k:0 for k in CODECS}; secs={k:0. for k in CODECS}
        fcost={k:0 for k in KS}; ferr={k:0 for k in KS}; concs=[]; periods=[]; pbytes=0
        for i,raw in enumerate(data):
            b=raw.tobytes()
            for name,(enc,dec) in CODECS.items():
                t=time.perf_counter(); packed=enc(b); secs[name]+=time.perf_counter()-t
                assert dec(packed)==b
                totals[name]+=cost(1+min(len(b),len(packed)))
            if i<FFT_PAGES:
                c,p,pb,r=fft_trial(raw); concs.append(c);periods.append(p);pbytes+=pb
                for k,(size,errors) in r.items(): fcost[k]+=size;ferr[k]+=errors
        print(f'workload={kind} raw_bytes={PAGES*BLOCK} raw_codecs_pct='+','.join(f'{k}:{100*v/(PAGES*BLOCK):.5f}' for k,v in totals.items()),flush=True)
        print('  encode_seconds='+','.join(f'{k}:{v:.5f}' for k,v in secs.items()),flush=True)
        print(f'  fft_top64_ac_energy_pct={np.mean(concs):.5f} exact_period_bits={min(periods)}..{max(periods)} periodic_storage_pct={100*pbytes/(FFT_PAGES*BLOCK):.5f}',flush=True)
        print('  fft_residual_pct='+','.join(f'{k}:{100*v/(FFT_PAGES*BLOCK):.5f}' for k,v in fcost.items())+' predictor_bit_error_pct='+','.join(f'{k}:{100*v/(FFT_PAGES*BLOCK*8):.5f}' for k,v in ferr.items())+' reconstruction_errors=0',flush=True)
