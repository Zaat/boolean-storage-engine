"""Exact dictionary deduplication accounting, not a storage-engine benchmark.
Reconstruct every group via references and compare against original. Size model
includes distinct raw groups, fixed-width packed references, and count headers;
excludes hash tables, allocator, and mutable reference bookkeeping.
"""
import numpy as np

N = 16 * 1024 * 1024
BLOCK = 32768
SIZES = (1, 2, 4, 8, 16, 32, 64, 256, 1024, 4096, 32768)


def original():
    x = np.arange(N // 8, dtype=np.uint64)
    x += np.uint64(0x9E3779B97F4A7C15)
    x = (x ^ (x >> 30)) * np.uint64(0xBF58476D1CE4E5B9)
    x = (x ^ (x >> 27)) * np.uint64(0x94D049BB133111EB)
    x ^= x >> 31
    mask = (x & 3) == 0
    x[mask] = np.where((x[mask] & 4) != 0, np.uint64(0xFFFFFFFFFFFFFFFF), np.uint64(0))
    return x.astype('<u8', copy=False).view(np.uint8)


def dedup(raw, group, header):
    groups = raw.view(np.dtype((np.void, group)))
    dictionary, refs = np.unique(groups, return_inverse=True)
    distinct = len(dictionary)
    width = (distinct - 1).bit_length()
    assert np.array_equal(dictionary[refs], groups)
    return distinct, len(groups), distinct * group + (len(groups) * width + 7) // 8 + header, width


if __name__ == '__main__':
    data = original()
    print(f'logical_bytes={len(data)} block_bytes={BLOCK} baseline_reference_ratio=0.76275', flush=True)
    for g in SIZES:
        unique, total, size, width = dedup(data, g, 8)
        local = sum(dedup(data[i:i+BLOCK], g, 12)[2] for i in range(0, len(data), BLOCK))
        print(f'group_bytes={g} groups={total} distinct={unique} duplicate_pct={100*(1-unique/total):.6f} global_ref_bits={width} global_bytes={size} global_pct={100*size/len(data):.6f} local_bytes={local} local_pct={100*local/len(data):.6f} errors=0', flush=True)
    repeat = np.tile(data[:BLOCK], len(data)//BLOCK)
    for g in (64, 4096, BLOCK):
        unique, total, size, width = dedup(repeat, g, 8)
        print(f'repeated_block_control group_bytes={g} groups={total} distinct={unique} global_bytes={size} global_pct={100*size/len(repeat):.6f} errors=0', flush=True)
