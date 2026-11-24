#ifndef V33_CODEC_H
#define V33_CODEC_H

/* Experimental adaptive block format. The legacy extent allocator requires
 * at least 16 encoded bytes; lengths and padding are accounted for explicitly.
 * Only this codec may read these blocks. No generator or FFT at decode time. */
enum { A33_COMPACT = 0x81, A33_SPARSE = 0x85, A33_RUNS = 0x87, A33_PERIOD = 0x89 };

static size_t a33_cost(size_t n) {
    return PAD(n < 16 ? 16 : n);
}

static size_t a33_delta(uint8_t *out, size_t n, size_t limit, size_t value) {
    do {
        if (n >= limit)
            return limit + 1;
        out[n++] = (value & 127) | (value >= 128 ? 128 : 0);
        value >>= 7;
    } while (value);
    return n;
}

/* Store every differing bit as a positive gap. Count-free stream uses zero
 * padding as terminator only when the allocator's minimum extent needs it. */
static size_t a33_positions(const uint64_t *p, const uint64_t *pattern, size_t period, int runs,
                            uint8_t *out, size_t n, size_t limit) {
    size_t prev = 0;
    uint64_t carry = p[0] & 1;
    for (size_t i = 0; i < W; ++i) {
        uint64_t x = runs ? p[i] ^ ((p[i] << 1) | carry) : p[i] ^ pattern[i % period];
        carry = p[i] >> 63;
        while (x) {
            size_t pos = i * 64 + __builtin_ctzll(x) + 1;
            n = a33_delta(out, n, limit, pos - prev);
            if (n > limit)
                return n;
            prev = pos;
            x &= x - 1;
        }
    }
    if (n < 16) {
        if (limit < 16)
            return limit + 1;
        memset(out + n, 0, 16 - n);
        n = 16;
    }
    return n;
}

static size_t a33_encode(const uint64_t *p, uint8_t *out, int adaptive) {
    _Alignas(8) uint8_t tmp[PS + 128], sign[MASK + 64];
    uint64_t lit[W], pattern[512];
    size_t n = encode(p, out, lit, sign);
    if (!adaptive || n == 16)
        return n;
    uint32_t h[4];
    memcpy(h, out, sizeof h);
    if (h[0] == 3) {
        size_t prefix = 2 * MASK + h[2], off = PAD(16 + prefix);
        memmove(out + 1, out + 16, prefix);
        memmove(out + 1 + prefix, out + off, n - off);
        out[0] = A33_COMPACT + h[3];
        n = 1 + prefix + n - off;
    }
    /* A sampled screen avoids expensive exception searches on random blocks.
     * Selection always compares real encoded extent costs, not the estimate. */
    size_t ones = 0, transitions = 0;
    for (size_t j = 0; j < W; j += 16) {
        uint64_t x = p[j];
        ones += __builtin_popcountll(x);
        transitions += __builtin_popcountll(x ^ (x << 1));
    }
    size_t samples = W / 16 * 64;
    if (ones < samples / 16 || ones > samples * 15 / 16) {
        uint64_t bg = ones > samples / 2 ? UINT64_MAX : 0;
        tmp[0] = A33_SPARSE + (bg != 0);
        size_t z = a33_positions(p, &bg, 1, 0, tmp, 1, a33_cost(n));
        if (a33_cost(z) < a33_cost(n)) {
            memcpy(out, tmp, z);
            n = z;
        }
    }
    if (transitions < samples / 16) {
        tmp[0] = A33_RUNS + (p[0] & 1);
        size_t z = a33_positions(p, NULL, 0, 1, tmp, 1, a33_cost(n));
        if (a33_cost(z) < a33_cost(n)) {
            memcpy(out, tmp, z);
            n = z;
        }
    }
    /* Autocorrelation at power-of-two word lags is the cheap version of the
     * research FFT detector. Majority of five stored repeats estimates a
     * template; every actual deviation is then stored, so screening is safe. */
    for (size_t period = 1; period <= 512 && period * 8 <= W; period *= 2) {
        size_t diff = 0;
        size_t step = (W - period + 63) / 64;
        for (size_t j = period; j < W; j += step) {
            diff += __builtin_popcountll(p[j] ^ p[j - period]);
            if (diff > 128)
                break;
        }
        size_t tested = (W - period + step - 1) / step;
        if (diff > 128 || diff * 25 > tested * 64)
            continue;
        for (size_t j = 0; j < period; ++j) {
            uint64_t a = p[j], b = p[j + period], c = p[j + period * 2];
            uint64_t d = p[j + period * 3], e = p[j + period * 4];
            uint64_t any = a | b | c, two = (a & b) | (a & c) | (b & c);
            pattern[j] = (a & b & c) | (two & (d | e)) | (any & d & e);
        }
        tmp[0] = A33_PERIOD;
        uint16_t words = period;
        memcpy(tmp + 1, &words, sizeof words);
        memcpy(tmp + 3, pattern, period * 8);
        size_t z = a33_positions(p, pattern, period, 0, tmp, 3 + period * 8, a33_cost(n));
        if (a33_cost(z) < a33_cost(n)) {
            memcpy(out, tmp, z);
            n = z;
        }
        /* The first strong period is sufficient for this bounded detector. */
        break;
    }
    return n;
}

/* Strict length/position checks for the new modes. The legacy decoder is
 * called only after verifying its header and counts against the masks. */
static int a33_decode(const uint8_t *in, size_t n, uint64_t *p) {
    if (n < 16 || n > PS + 16)
        return 0;
    _Alignas(8) uint8_t scratch[PS + 128] = {0};
    if (in[0] <= 3 || (in[0] >= A33_COMPACT && in[0] < A33_SPARSE)) {
        uint32_t h[4] = {0};
        int compact = in[0] >= A33_COMPACT;
        if (!compact) {
            memcpy(h, in, 16);
            if (h[0] > 3)
                return 0;
        } else {
            h[0] = 3;
            h[3] = in[0] - A33_COMPACT;
        }
        if (h[0] == 0 || h[0] == 2) {
            if (n != (h[0] == 0 ? PS + 16 : 16) || h[1] > (h[0] == 2) || h[2] || h[3])
                return 0;
            memcpy(scratch, in, n);
            decode(scratch, p);
            return 1;
        }
        size_t start = compact ? 1 : 16, masks = h[0] == 3 ? 2 * MASK : MASK, k = 0;
        if (n < start + masks || h[3] > (h[0] == 3 ? 3U : 0U))
            return 0;
        for (size_t i = 0; i < masks; ++i) {
            unsigned t = in[start + i];
            k += h[0] == 3 ? !!(t & 3) + !!(t & 12) + !!(t & 48) + !!(t & 192)
                           : __builtin_popcount(t);
        }
        size_t sb = (W - k + 7) / 8, prefix = masks + sb;
        size_t body = h[0] == 3 ? k / 4 * 31 + k % 4 * 8 : k * 8;
        size_t off = PAD(16 + prefix);
        if (n != (compact ? 1 + prefix + body : off + body) || off + body > PS + 16)
            return 0;
        if (compact) {
            h[1] = k;
            h[2] = sb;
            memcpy(scratch, h, 16);
            memcpy(scratch + 16, in + 1, prefix);
            memcpy(scratch + off, in + 1 + prefix, body);
        } else {
            if (h[1] != k || h[2] != sb)
                return 0;
            memcpy(scratch, in, n);
        }
        decode(scratch, p);
        return 1;
    }
    size_t start = 1, pos = 0;
    int runs = in[0] == A33_RUNS || in[0] == A33_RUNS + 1;
    if (in[0] == A33_PERIOD) {
        uint16_t period;
        memcpy(&period, in + 1, 2);
        if (!period || period > 512 || W % period || n < 3 + (size_t)period * 8)
            return 0;
        for (size_t i = 0; i < W; ++i)
            p[i] = ld64(in + 3 + (i % period) * 8);
        start = 3 + period * 8;
    } else if (runs || in[0] == A33_SPARSE || in[0] == A33_SPARSE + 1) {
        memset(p, (in[0] == A33_RUNS + 1 || in[0] == A33_SPARSE + 1) && !runs ? 255 : 0, PS);
    } else
        return 0;
    /* Runs are reconstructed by prefix XOR of transition bits. */
    if (runs && in[0] == A33_RUNS + 1)
        p[0] = 1;
    while (start < n) {
        if (!in[start]) {
            if (n != 16)
                return 0;
            while (start < n)
                if (in[start++])
                    return 0;
            break;
        }
        size_t delta = 0;
        unsigned shift = 0, c;
        do {
            if (start == n || shift > 18)
                return 0;
            c = in[start++];
            delta |= (size_t)(c & 127) << shift;
            shift += 7;
        } while (c & 128);
        if (!delta || delta > PS * 8 - pos || (runs && pos + delta == 1))
            return 0;
        pos += delta;
        p[(pos - 1) / 64] ^= 1ULL << ((pos - 1) % 64);
    }
    if (runs) {
        uint64_t carry = 0;
        for (size_t i = 0; i < W; ++i) {
            uint64_t x = p[i];
            x ^= x << 1;
            x ^= x << 2;
            x ^= x << 4;
            x ^= x << 8;
            x ^= x << 16;
            x ^= x << 32;
            p[i] = x ^ carry;
            carry = -(p[i] >> 63);
        }
    }
    return 1;
}
#endif
