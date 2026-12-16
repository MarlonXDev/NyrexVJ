#include "core/ed25519.hpp"

#include <cstring>
#include <vector>

namespace nvj::ed25519 {

namespace {

using u8 = std::uint8_t;
using u64 = std::uint64_t;
using i64 = std::int64_t;
using Field = std::array<i64, 16>;

constexpr u64 kRound[80] = {0x428a2f98d728ae22ull, 0x7137449123ef65cdull, 0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull, 0x3956c25bf348b538ull, 0x59f111f1b605d019ull, 0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull, 0xd807aa98a3030242ull, 0x12835b0145706fbeull, 0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull, 0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull, 0x9bdc06a725c71235ull, 0xc19bf174cf692694ull, 0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull, 0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull, 0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull, 0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull, 0x983e5152ee66dfabull, 0xa831c66d2db43210ull, 0xb00327c898fb213full, 0xbf597fc7beef0ee4ull, 0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull, 0x06ca6351e003826full, 0x142929670a0e6e70ull, 0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull, 0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull, 0x650a73548baf63deull, 0x766a0abb3c77b2a8ull, 0x81c2c92e47edaee6ull, 0x92722c851482353bull, 0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull, 0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull, 0xd192e819d6ef5218ull, 0xd69906245565a910ull, 0xf40e35855771202aull, 0x106aa07032bbd1b8ull, 0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull, 0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull, 0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull, 0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull, 0x748f82ee5defb2fcull, 0x78a5636f43172f60ull, 0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull, 0x90befffa23631e28ull, 0xa4506cebde82bde9ull, 0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull, 0xca273eceea26619cull, 0xd186b8c721c0c207ull, 0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull, 0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull, 0x113f9804bef90daeull, 0x1b710b35131c471bull, 0x28db77f523047d84ull, 0x32caab7b40c72493ull, 0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull, 0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull, 0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull};
constexpr u64 kStart[8] = {0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull, 0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull, 0x510e527fade682d1ull, 0x9b05688c2b3e6c1full, 0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull};

u64 rotr(u64 x, int n) {
    return (x >> n) | (x << (64 - n));
}

u64 load64(const u8* p) {
    u64 v = 0;
    for (int i = 0; i < 8; ++i) {
        v = (v << 8) | p[i];
    }
    return v;
}

void block(u64* h, const u8* p) {
    u64 w[80];
    for (int i = 0; i < 16; ++i) {
        w[i] = load64(p + 8 * i);
    }
    for (int i = 16; i < 80; ++i) {
        const u64 s0 = rotr(w[i - 15], 1) ^ rotr(w[i - 15], 8) ^ (w[i - 15] >> 7);
        const u64 s1 = rotr(w[i - 2], 19) ^ rotr(w[i - 2], 61) ^ (w[i - 2] >> 6);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    u64 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
    for (int i = 0; i < 80; ++i) {
        const u64 t1 = k + (rotr(e, 14) ^ rotr(e, 18) ^ rotr(e, 41)) + ((e & f) ^ (~e & g)) + kRound[i] + w[i];
        const u64 t2 = (rotr(a, 28) ^ rotr(a, 34) ^ rotr(a, 39)) + ((a & b) ^ (a & c) ^ (b & c));
        k = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += k;
}

void carry(Field& o) {
    for (int i = 0; i < 16; ++i) {
        o[i] += (i64(1) << 16);
        const i64 c = o[i] >> 16;
        o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
        o[i] -= c << 16;
    }
}

void select(Field& p, Field& q, int b) {
    const i64 c = ~(i64(b) - 1);
    for (int i = 0; i < 16; ++i) {
        const i64 t = c & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

void pack(u8* o, const Field& n) {
    Field t = n;
    Field m{};
    carry(t);
    carry(t);
    carry(t);
    for (int j = 0; j < 2; ++j) {
        m[0] = t[0] - 0xffed;
        for (int i = 1; i < 15; ++i) {
            m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        const int b = static_cast<int>((m[15] >> 16) & 1);
        m[14] &= 0xffff;
        select(t, m, 1 - b);
    }
    for (int i = 0; i < 16; ++i) {
        o[2 * i] = static_cast<u8>(t[i] & 0xff);
        o[2 * i + 1] = static_cast<u8>(t[i] >> 8);
    }
}

bool sameBytes(const u8* a, const u8* b) {
    u8 d = 0;
    for (int i = 0; i < 32; ++i) {
        d |= static_cast<u8>(a[i] ^ b[i]);
    }
    return d == 0;
}

bool different(const Field& a, const Field& b) {
    u8 c[32];
    u8 d[32];
    pack(c, a);
    pack(d, b);
    return !sameBytes(c, d);
}

int parity(const Field& a) {
    u8 d[32];
    pack(d, a);
    return d[0] & 1;
}

void unpack(Field& o, const u8* n) {
    for (int i = 0; i < 16; ++i) {
        o[i] = n[2 * i] + (i64(n[2 * i + 1]) << 8);
    }
    o[15] &= 0x7fff;
}

Field add(const Field& a, const Field& b) {
    Field o;
    for (int i = 0; i < 16; ++i) {
        o[i] = a[i] + b[i];
    }
    return o;
}

Field sub(const Field& a, const Field& b) {
    Field o;
    for (int i = 0; i < 16; ++i) {
        o[i] = a[i] - b[i];
    }
    return o;
}

Field mul(const Field& a, const Field& b) {
    i64 t[31] = {};
    for (int i = 0; i < 16; ++i) {
        for (int j = 0; j < 16; ++j) {
            t[i + j] += a[i] * b[j];
        }
    }
    for (int i = 0; i < 15; ++i) {
        t[i] += 38 * t[i + 16];
    }
    Field o;
    for (int i = 0; i < 16; ++i) {
        o[i] = t[i];
    }
    carry(o);
    carry(o);
    return o;
}

Field square(const Field& a) {
    return mul(a, a);
}

Field power(const Field& base, const u8* exponent) {
    Field r{};
    r[0] = 1;
    for (int i = 255; i >= 0; --i) {
        r = square(r);
        if ((exponent[i / 8] >> (i & 7)) & 1) {
            r = mul(r, base);
        }
    }
    return r;
}

Field small(i64 value) {
    Field f{};
    f[0] = value & 0xffff;
    f[1] = value >> 16;
    return f;
}

Field invert(const Field& a) {
    u8 e[32];
    std::memset(e, 0xff, sizeof(e));
    e[0] = 0xeb;
    e[31] = 0x7f;
    return power(a, e);
}

Field pow2523(const Field& a) {
    u8 e[32];
    std::memset(e, 0xff, sizeof(e));
    e[0] = 0xfd;
    e[31] = 0x0f;
    return power(a, e);
}

struct Constants {
    Field zero{};
    Field one{};
    Field d{};
    Field d2{};
    Field i{};
    std::array<Field, 4> base{};
    bool ok = false;
};

using Point = std::array<Field, 4>;

void addPoint(Point& p, const Point& q, const Constants& k) {
    const Field a = mul(sub(p[1], p[0]), sub(q[1], q[0]));
    const Field b = mul(add(p[0], p[1]), add(q[0], q[1]));
    const Field c = mul(mul(p[3], q[3]), k.d2);
    Field d = mul(p[2], q[2]);
    d = add(d, d);
    const Field e = sub(b, a);
    const Field f = sub(d, c);
    const Field g = add(d, c);
    const Field h = add(b, a);
    p[0] = mul(e, f);
    p[1] = mul(h, g);
    p[2] = mul(g, f);
    p[3] = mul(e, h);
}

void swapPoints(Point& p, Point& q, int b) {
    for (int i = 0; i < 4; ++i) {
        select(p[i], q[i], b);
    }
}

void packPoint(u8* r, const Point& p) {
    const Field zi = invert(p[2]);
    const Field tx = mul(p[0], zi);
    const Field ty = mul(p[1], zi);
    pack(r, ty);
    r[31] ^= static_cast<u8>(parity(tx) << 7);
}

Point scalarMult(Point q, const u8* s, const Constants& k) {
    Point p = {k.zero, k.one, k.one, k.zero};
    for (int i = 255; i >= 0; --i) {
        const int b = (s[i / 8] >> (i & 7)) & 1;
        swapPoints(p, q, b);
        addPoint(q, p, k);
        addPoint(p, p, k);
        swapPoints(p, q, b);
    }
    return p;
}

bool unpackNegative(Point& r, const u8* p, const Constants& k) {
    r[2] = k.one;
    unpack(r[1], p);
    Field num = square(r[1]);
    Field den = mul(num, k.d);
    num = sub(num, r[2]);
    den = add(r[2], den);
    const Field den2 = square(den);
    const Field den4 = square(den2);
    const Field den6 = mul(den4, den2);
    Field t = mul(mul(den6, num), den);
    t = pow2523(t);
    t = mul(mul(mul(t, num), den), den);
    r[0] = mul(t, den);
    Field check = mul(square(r[0]), den);
    if (different(check, num)) {
        r[0] = mul(r[0], k.i);
    }
    check = mul(square(r[0]), den);
    if (different(check, num)) {
        return false;
    }
    if (parity(r[0]) == (p[31] >> 7)) {
        r[0] = sub(k.zero, r[0]);
    }
    r[3] = mul(r[0], r[1]);
    return true;
}

Constants makeConstants() {
    Constants k;
    k.one[0] = 1;
    const Field minus = sub(k.zero, small(121665));
    k.d = mul(minus, invert(small(121666)));
    k.d2 = add(k.d, k.d);
    u8 e[32];
    std::memset(e, 0xff, sizeof(e));
    e[0] = 0xfb;
    e[31] = 0x1f;
    k.i = power(small(2), e);
    u8 encoded[32];
    std::memset(encoded, 0x66, sizeof(encoded));
    encoded[0] = 0x58;
    Point negative;
    if (!unpackNegative(negative, encoded, k)) {
        return k;
    }
    k.base = negative;
    k.base[0] = sub(k.zero, negative[0]);
    k.base[3] = sub(k.zero, negative[3]);
    u8 check[32];
    packPoint(check, k.base);
    k.ok = sameBytes(check, encoded);
    return k;
}

const Constants& constants() {
    static const Constants k = makeConstants();
    return k;
}

constexpr i64 kOrder[32] = {0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10};

void reduceModOrder(u8* r, i64* x) {
    for (int i = 63; i >= 32; --i) {
        i64 c = 0;
        int j = i - 32;
        for (; j < i - 12; ++j) {
            x[j] += c - 16 * x[i] * kOrder[j - (i - 32)];
            c = (x[j] + 128) >> 8;
            x[j] -= c * 256;
        }
        x[j] += c;
        x[i] = 0;
    }
    i64 c = 0;
    for (int j = 0; j < 32; ++j) {
        x[j] += c - (x[31] >> 4) * kOrder[j];
        c = x[j] >> 8;
        x[j] &= 255;
    }
    for (int j = 0; j < 32; ++j) {
        x[j] -= c * kOrder[j];
    }
    for (int i = 0; i < 32; ++i) {
        x[i + 1] += x[i] >> 8;
        r[i] = static_cast<u8>(x[i] & 255);
    }
}

bool scalarInRange(const u8* s) {
    for (int i = 31; i >= 0; --i) {
        if (s[i] < kOrder[i]) {
            return true;
        }
        if (s[i] > kOrder[i]) {
            return false;
        }
    }
    return false;
}

int hexValue(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool fromHex(const std::string& text, u8* out, std::size_t size) {
    if (text.size() != size * 2) {
        return false;
    }
    for (std::size_t i = 0; i < size; ++i) {
        const int high = hexValue(text[2 * i]);
        const int low = hexValue(text[2 * i + 1]);
        if (high < 0 || low < 0) {
            return false;
        }
        out[i] = static_cast<u8>((high << 4) | low);
    }
    return true;
}

}

std::array<std::uint8_t, 64> sha512(const std::uint8_t* data, std::size_t size) {
    u64 h[8];
    std::memcpy(h, kStart, sizeof(h));
    std::size_t done = 0;
    while (size - done >= 128) {
        block(h, data + done);
        done += 128;
    }
    u8 tail[256] = {};
    const std::size_t rest = size - done;
    if (rest > 0) {
        std::memcpy(tail, data + done, rest);
    }
    tail[rest] = 0x80;
    const std::size_t total = rest + 17 <= 128 ? 128 : 256;
    const u64 bits = static_cast<u64>(size) * 8u;
    for (int i = 0; i < 8; ++i) {
        tail[total - 1 - i] = static_cast<u8>(bits >> (8 * i));
    }
    tail[total - 9] = static_cast<u8>(static_cast<u64>(size) >> 61);
    block(h, tail);
    if (total == 256) {
        block(h, tail + 128);
    }
    std::array<std::uint8_t, 64> out{};
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j < 8; ++j) {
            out[static_cast<std::size_t>(8 * i + j)] = static_cast<u8>(h[i] >> (56 - 8 * j));
        }
    }
    return out;
}

bool verify(const std::uint8_t* signature, const std::uint8_t* message, std::size_t size, const std::uint8_t* publicKey) {
    const Constants& k = constants();
    if (!k.ok || signature == nullptr || publicKey == nullptr || (message == nullptr && size > 0)) {
        return false;
    }
    if (!scalarInRange(signature + 32)) {
        return false;
    }
    Point negativeA;
    if (!unpackNegative(negativeA, publicKey, k)) {
        return false;
    }
    std::vector<u8> joined(64 + size);
    std::memcpy(joined.data(), signature, 32);
    std::memcpy(joined.data() + 32, publicKey, 32);
    if (size > 0) {
        std::memcpy(joined.data() + 64, message, size);
    }
    const std::array<std::uint8_t, 64> digest = sha512(joined.data(), joined.size());
    i64 wide[64];
    for (int i = 0; i < 64; ++i) {
        wide[i] = digest[static_cast<std::size_t>(i)];
    }
    u8 h[32];
    reduceModOrder(h, wide);
    Point p = scalarMult(negativeA, h, k);
    const Point q = scalarMult(k.base, signature + 32, k);
    addPoint(p, q, k);
    u8 t[32];
    packPoint(t, p);
    return sameBytes(signature, t);
}

bool verifyHex(const std::string& signature, const std::string& message, const std::string& publicKeyHex) {
    u8 key[32];
    if (signature.size() != 64 || !fromHex(publicKeyHex, key, sizeof(key))) {
        return false;
    }
    return verify(reinterpret_cast<const u8*>(signature.data()), reinterpret_cast<const u8*>(message.data()), message.size(), key);
}

}
