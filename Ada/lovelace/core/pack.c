/*
 * What a repository of Fossil takes beside SQLite (see pack.h).
 */
#include "pack.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void write_hex(char *to, const unsigned char *bytes, int n)
{
    static const char digits[] = "0123456789abcdef";
    for (int i = 0; i < n; i++) {
        to[i * 2] = digits[bytes[i] >> 4];
        to[i * 2 + 1] = digits[bytes[i] & 15];
    }
    to[n * 2] = 0;
}

/* ---- deflate ---- */

/* What is there already is said by how long it is, and how far back. Each symbol has a least value, and so many bits for what is more. */
static const short long_from[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const char long_bits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const short far_from[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const char far_bits[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
enum { LONGEST = 258, FARTHEST = 32768, HASHES = 4096, TRIES = 48 };

static uint32_t adler32(const unsigned char *s, size_t n)
{
    uint32_t a = 1, b = 0;
    while (n) {
        const size_t some = n < 5552 ? n : 5552;   /* After so many it could be more than 32 bits. */
        for (size_t i = 0; i < some; i++) b += a += *s++;
        a %= 65521;
        b %= 65521;
        n -= some;
    }
    return b << 16 | a;
}

/* Bits fill each byte from its lowest on. */
typedef struct { unsigned char *at; size_t n; uint32_t bits; int held; } writer;

static void put(writer *w, uint32_t bits, int n)
{
    w->bits |= bits << w->held;
    for (w->held += n; w->held >= 8; w->held -= 8) {
        w->at[w->n++] = (unsigned char)w->bits;
        w->bits >>= 8;
    }
}

/* But a code begins with its highest. These are the fixed ones: 0 to 255 is a byte, 256 the end, and more says how long. */
static void put_symbol(writer *w, int symbol)
{
    const int n = symbol < 144 ? 8 : symbol < 256 ? 9 : symbol < 280 ? 7 : 8;
    const uint32_t code = (uint32_t)(symbol < 144 ? 48 + symbol : symbol < 256 ? 400 + symbol - 144 : symbol < 280 ? symbol - 256 : 192 + symbol - 280);
    uint32_t turned = 0;
    for (int i = 0; i < n; i++) turned |= (code >> i & 1) << (n - 1 - i);
    put(w, turned, n);
}

static void put_match(writer *w, int length, int back)
{
    int l = 28, f = 29;
    uint32_t turned = 0;
    while (long_from[l] > length) l--;
    while (far_from[f] > back) f--;
    put_symbol(w, 257 + l);
    put(w, (uint32_t)(length - long_from[l]), long_bits[l]);
    for (int i = 0; i < 5; i++) turned |= ((uint32_t)f >> i & 1) << (4 - i);
    put(w, turned, 5);
    put(w, (uint32_t)(back - far_from[f]), far_bits[f]);
}

static unsigned hash_of(const unsigned char *s) { return ((unsigned)(s[0] | s[1] << 8 | s[2] << 16) * 2654435761u) >> 20; }

unsigned char *pack_zlib(const void *data, size_t size, size_t *packed)
{
    const unsigned char *s = data;
    const int n = (int)size;
    int last[HASHES], *before = malloc((size + 1) * sizeof *before);       /* where three bytes with this hash were last, and before that */
    writer w = {malloc(size + size / 8 + 16), 0, 0, 0};
    const uint32_t sum = adler32(s, size);
    if (!before || !w.at || size > INT32_MAX / 2) abort();
    memset(last, -1, sizeof last);
    put(&w, 0x78, 8);
    put(&w, 0x9c, 8);
    put(&w, 1, 1);                                 /* the last block, */
    put(&w, 1, 2);                                 /* with the fixed codes */
    for (int i = 0; i < n;) {
        int best = 0, back = 0, step = 1;
        if (i + 3 <= n) {
            const int most = n - i < LONGEST ? n - i : LONGEST;
            int tries = TRIES;
            for (int k = last[hash_of(s + i)]; k >= 0 && i - k <= FARTHEST && tries--; k = before[k]) {
                int same = 0;
                while (same < most && s[k + same] == s[i + same]) same++;
                if (same <= best) continue;
                best = same;
                back = i - k;
                if (same == most) break;
            }
        }
        if (best >= 3) put_match(&w, step = best, back);
        else put_symbol(&w, s[i]);
        for (; step--; i++)
            if (i + 3 <= n) {
                const unsigned h = hash_of(s + i);
                before[i] = last[h];
                last[h] = i;
            }
    }
    put_symbol(&w, 256);
    put(&w, 0, 7);                                 /* to the next byte */
    w.held = 0;
    w.bits = 0;
    for (int i = 24; i >= 0; i -= 8) put(&w, sum >> i & 255, 8);
    free(before);
    *packed = w.n;
    return w.at;
}

/* ---- and back ---- */

typedef struct { const unsigned char *at; size_t n; uint32_t bits; int held; bool bad; } reader_of_bits;

static int take(reader_of_bits *r, int n)
{
    int value;
    for (; r->held < n; r->held += 8, r->at++, r->n--) {
        if (!r->n) {
            r->bad = true;
            return 0;
        }
        r->bits |= (uint32_t)*r->at << r->held;
    }
    value = (int)(r->bits & ((1u << n) - 1));
    r->bits >>= n;
    r->held -= n;
    return value;
}

/* A code by how many symbols there are of each length, and the symbols in the order of their codes. Within a length these go up by one. */
typedef struct { short many[16], symbol[288]; } code;

static bool code_of(code *c, const unsigned char *length, int n)
{
    int from[17] = {0}, room = 1;
    memset(c->many, 0, sizeof c->many);
    for (int i = 0; i < n; i++) c->many[length[i]]++;
    for (int i = 1; i < 16; i++) {
        room = room * 2 - c->many[i];
        if (room < 0) return false;                /* more than there are */
        from[i + 1] = from[i] + c->many[i];
    }
    for (int i = 0; i < n; i++)
        if (length[i]) c->symbol[from[length[i]]++] = (short)i;
    return !room || n - c->many[0] <= 1;           /* If some are left over, there is only one symbol, or none. */
}

static int symbol_of(reader_of_bits *r, const code *c)
{
    int value = 0, first = 0, at = 0;
    for (int n = 1; n < 16 && !r->bad; n++) {
        value |= take(r, 1);
        if (value - first < c->many[n]) return c->symbol[at + value - first];
        at += c->many[n];
        first = (first + c->many[n]) * 2;
        value *= 2;
    }
    r->bad = true;
    return 0;
}

/* The codes of a block, which it begins with. They are packed as well, by a code that comes before them. */
static bool read_codes(reader_of_bits *r, code *what, code *far)
{
    static const unsigned char order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    unsigned char length[288 + 32] = {0};
    const int n = 257 + take(r, 5), m = 1 + take(r, 5), k = 4 + take(r, 4);
    if (n > 286 || m > 30) return false;
    for (int i = 0; i < k; i++) length[order[i]] = (unsigned char)take(r, 3);
    if (r->bad || !code_of(what, length, 19)) return false;
    memset(length, 0, sizeof length);
    for (int i = 0; i < n + m;) {
        const int symbol = symbol_of(r, what);
        const int again = symbol < 16 ? 1 : symbol == 16 ? 3 + take(r, 2) : symbol == 17 ? 3 + take(r, 3) : 11 + take(r, 7);
        const int is = symbol < 16 ? symbol : symbol > 16 ? 0 : i ? length[i - 1] : -1;
        if (r->bad || is < 0 || i + again > n + m) return false;
        for (int t = 0; t < again; t++) length[i++] = (unsigned char)is;
    }
    return length[256] && code_of(what, length, n) && code_of(far, length + n, m);
}

static bool fixed_codes(code *what, code *far)
{
    unsigned char length[288];
    for (int i = 0; i < 288; i++) length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    code_of(what, length, 288);
    memset(length, 5, 32);
    return code_of(far, length, 32);
}

bool unpack_zlib(const void *packed, size_t n, void *data, size_t size)
{
    const unsigned char *s = packed;
    unsigned char *to = data;
    size_t at = 0;
    reader_of_bits r = {s + 2, n - 2, 0, 0, false};
    uint32_t sum = 0;
    bool last = false;
    /* deflate with a window that is no larger than there is one, and no dictionary */
    if (n < 6 || (s[0] & 15) != 8 || s[0] >> 4 > 7 || (s[0] << 8 | s[1]) % 31 || s[1] & 32) return false;
    while (!last) {
        code what, far;
        int kind;
        last = take(&r, 1);
        kind = take(&r, 2);
        if (r.bad || kind == 3) return false;
        if (!kind) {                               /* as it is, from the next byte on */
            size_t some;
            if (r.n < 4) return false;
            some = (size_t)(r.at[0] | r.at[1] << 8);
            if ((r.at[2] | r.at[3] << 8) != (int)(some ^ 0xffff) || r.n - 4 < some || size - at < some) return false;
            if (some) memcpy(to + at, r.at + 4, some);
            at += some;
            r = (reader_of_bits){r.at + 4 + some, r.n - 4 - some, 0, 0, false};
            continue;
        }
        if (!(kind == 1 ? fixed_codes(&what, &far) : read_codes(&r, &what, &far))) return false;
        for (int symbol; (symbol = symbol_of(&r, &what)) != 256 || r.bad;) {
            size_t length, back;
            int f;
            if (r.bad) return false;
            if (symbol < 256) {
                if (at == size) return false;
                to[at++] = (unsigned char)symbol;
                continue;
            }
            if (symbol > 285) return false;
            length = (size_t)(long_from[symbol - 257] + take(&r, long_bits[symbol - 257]));
            f = symbol_of(&r, &far);
            if (r.bad || f > 29) return false;
            back = (size_t)(far_from[f] + take(&r, far_bits[f]));
            if (r.bad || back > at || size - at < length) return false;
            for (; length--; at++) to[at] = to[at - back];         /* It may go on into what it writes. */
        }
    }
    if (r.n < 4) return false;
    for (int i = 0; i < 4; i++) sum = sum << 8 | r.at[i];
    return at == size && sum == adler32(to, size);
}

/* ---- SHA3-256 ---- */

static uint64_t left(uint64_t x, int by) { return x << by | x >> (64 - by); }

static void keccak(uint64_t a[25])
{
    static const uint64_t constant[24] = {
        0x0000000000000001, 0x0000000000008082, 0x800000000000808a, 0x8000000080008000, 0x000000000000808b, 0x0000000080000001, 0x8000000080008081, 0x8000000000008009,
        0x000000000000008a, 0x0000000000000088, 0x0000000080008009, 0x000000008000000a, 0x000000008000808b, 0x800000000000008b, 0x8000000000008089, 0x8000000000008003,
        0x8000000000008002, 0x8000000000000080, 0x000000000000800a, 0x800000008000000a, 0x8000000080008081, 0x8000000000008080, 0x0000000080000001, 0x8000000080008008};
    /* Beginning with the second, each goes to the place of the next one, and is turned on the way. */
    static const char place[24] = {10, 7, 11, 17, 18, 3, 5, 16, 8, 21, 24, 4, 15, 23, 19, 13, 12, 2, 20, 14, 22, 9, 6, 1};
    static const char turn[24] = {1, 3, 6, 10, 15, 21, 28, 36, 45, 55, 2, 14, 27, 41, 56, 8, 25, 43, 62, 18, 39, 61, 20, 44};
    for (int round = 0; round < 24; round++) {
        uint64_t c[5], moved = a[1];
        for (int x = 0; x < 5; x++) c[x] = a[x] ^ a[x + 5] ^ a[x + 10] ^ a[x + 15] ^ a[x + 20];
        for (int i = 0; i < 25; i++) a[i] ^= c[(i + 4) % 5] ^ left(c[(i + 1) % 5], 1);
        moved = a[1];
        for (int i = 0; i < 24; i++) {
            const uint64_t was = a[(int)place[i]];
            a[(int)place[i]] = left(moved, turn[i]);
            moved = was;
        }
        for (int y = 0; y < 25; y += 5) {
            memcpy(c, a + y, sizeof c);
            for (int x = 0; x < 5; x++) a[y + x] = c[x] ^ (~c[(x + 1) % 5] & c[(x + 2) % 5]);
        }
        a[0] ^= constant[round];
    }
}

void hash_sha3(const void *data, size_t size, char hex[65])
{
    enum { RATE = 136 };
    const unsigned char *s = data;
    unsigned char end[RATE] = {0}, name[32];
    uint64_t a[25] = {0};
    bool last = false;
    while (!last) {
        const unsigned char *block = s;
        if (size < RATE) {
            if (size) memcpy(end, s, size);
            end[size] ^= 0x06;
            end[RATE - 1] ^= 0x80;
            block = end;
            last = true;
        }
        for (int i = 0; i < RATE; i++) a[i / 8] ^= (uint64_t)block[i] << i % 8 * 8;
        keccak(a);
        s += RATE;
        size -= last ? size : RATE;
    }
    for (int i = 0; i < 32; i++) name[i] = (unsigned char)(a[i / 8] >> i % 8 * 8);
    write_hex(hex, name, 32);
}

/* ---- MD5 ---- */

static void md5_block(uint32_t h[4], const unsigned char *p)
{
    /* The first 32 bits of the fractional parts of the sines of 1 to 64 */
    static const uint32_t k[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
        0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
        0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
        0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
    static const char turn[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    uint32_t w[16], a = h[0], b = h[1], c = h[2], d = h[3];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] | (uint32_t)p[i * 4 + 1] << 8 | (uint32_t)p[i * 4 + 2] << 16 | (uint32_t)p[i * 4 + 3] << 24;
    for (int i = 0; i < 64; i++) {
        const uint32_t f = i < 16 ? (b & c) | (~b & d) : i < 32 ? (d & b) | (~d & c) : i < 48 ? b ^ c ^ d : c ^ (b | ~d);
        const int from = i < 16 ? i : i < 32 ? (5 * i + 1) % 16 : i < 48 ? (3 * i + 5) % 16 : 7 * i % 16, by = turn[i / 16][i % 4];
        const uint32_t sum = a + f + k[i] + w[from];
        a = d;
        d = c;
        c = b;
        b += sum << by | sum >> (32 - by);
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
}

void hash_md5(const void *data, size_t size, char hex[33])
{
    const unsigned char *s = data;
    const uint64_t bits = (uint64_t)size * 8;
    uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    unsigned char end[128] = {0}, sum[16];
    size_t whole = size / 64 * 64, rest = size - whole, last = rest < 56 ? 64 : 128;
    for (size_t i = 0; i < whole; i += 64) md5_block(h, s + i);
    if (rest) memcpy(end, s + whole, rest);
    end[rest] = 0x80;
    for (int i = 0; i < 8; i++) end[last - 8 + (size_t)i] = (unsigned char)(bits >> i * 8);
    for (size_t i = 0; i < last; i += 64) md5_block(h, end + i);
    for (int i = 0; i < 16; i++) sum[i] = (unsigned char)(h[i / 4] >> i % 4 * 8);
    write_hex(hex, sum, 16);
}
