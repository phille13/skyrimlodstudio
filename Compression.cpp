#include "Compression.h"
#include <stdexcept>

namespace lod {
namespace {
[[noreturn]] void fail(const char* m) { throw std::runtime_error(m); }

// ---------------------------------------------------------------- inflate
struct BitReader {
    const std::uint8_t* p; std::size_t n; std::size_t pos = 0; std::uint32_t buf = 0; int cnt = 0;
    int bits(int need) {
        while (cnt < need) {
            if (pos >= n) fail("Deflate stream is truncated");
            buf |= static_cast<std::uint32_t>(p[pos++]) << cnt; cnt += 8;
        }
        const int v = static_cast<int>(buf & ((1u << need) - 1));
        buf >>= need; cnt -= need; return v;
    }
};
struct Huffman { std::uint16_t count[16]{}; std::uint16_t symbol[320]{}; };

void build(Huffman& h, const std::uint8_t* lengths, int n) {
    for (auto& c : h.count) c = 0;
    for (int s = 0; s < n; ++s) ++h.count[lengths[s]];
    int left = 1;
    for (int len = 1; len < 16; ++len) { left <<= 1; left -= h.count[len]; if (left < 0) fail("Over-subscribed Huffman code"); }
    std::uint16_t offs[16]{};
    for (int len = 1; len < 15; ++len) offs[len + 1] = static_cast<std::uint16_t>(offs[len] + h.count[len]);
    for (int s = 0; s < n; ++s) if (lengths[s]) h.symbol[offs[lengths[s]]++] = static_cast<std::uint16_t>(s);
}
int decodeSym(BitReader& br, const Huffman& h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; ++len) {
        code |= br.bits(1);
        const int count = h.count[len];
        if (code - count < first) return h.symbol[index + (code - first)];
        index += count; first += count; first <<= 1; code <<= 1;
    }
    fail("Invalid Huffman code");
}
const std::uint16_t kLenBase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
const std::uint16_t kLenExtra[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
const std::uint16_t kDistBase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
const std::uint16_t kDistExtra[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

void inflateCodes(BitReader& br, std::vector<std::uint8_t>& out, std::size_t maxOut, const Huffman& lit, const Huffman& dist) {
    for (;;) {
        int sym = decodeSym(br, lit);
        if (sym < 256) {
            if (out.size() >= maxOut) fail("Inflated data exceeds size limit");
            out.push_back(static_cast<std::uint8_t>(sym));
        } else if (sym == 256) {
            return;
        } else {
            sym -= 257; if (sym >= 29) fail("Invalid length symbol");
            const std::size_t len = kLenBase[sym] + static_cast<std::size_t>(br.bits(kLenExtra[sym]));
            const int ds = decodeSym(br, dist); if (ds >= 30) fail("Invalid distance symbol");
            const std::size_t d = kDistBase[ds] + static_cast<std::size_t>(br.bits(kDistExtra[ds]));
            if (d > out.size()) fail("Deflate distance reaches before start of data");
            if (out.size() + len > maxOut) fail("Inflated data exceeds size limit");
            for (std::size_t i = 0; i < len; ++i) out.push_back(out[out.size() - d]);
        }
    }
}
}

std::vector<std::uint8_t> zlibInflate(const std::uint8_t* data, std::size_t size, std::size_t maxOutput) {
    if (size < 6) fail("zlib stream too short");
    if ((data[0] & 0x0f) != 8 || ((data[0] << 8) | data[1]) % 31 != 0 || (data[1] & 0x20)) fail("Unsupported zlib header");
    BitReader br{data + 2, size - 2};
    std::vector<std::uint8_t> out;
    int last;
    do {
        last = br.bits(1);
        const int type = br.bits(2);
        if (type == 0) {
            br.buf = 0; br.cnt = 0; // discard remaining bits of current byte
            if (br.pos + 4 > br.n) fail("Stored block truncated");
            const unsigned len = br.p[br.pos] | (br.p[br.pos + 1] << 8);
            const unsigned nlen = br.p[br.pos + 2] | (br.p[br.pos + 3] << 8);
            if ((len ^ 0xffffu) != nlen) fail("Stored block length mismatch");
            br.pos += 4;
            if (br.pos + len > br.n) fail("Stored block truncated");
            if (out.size() + len > maxOutput) fail("Inflated data exceeds size limit");
            out.insert(out.end(), br.p + br.pos, br.p + br.pos + len); br.pos += len;
        } else if (type == 1) {
            std::uint8_t l[288]; int i = 0;
            for (; i < 144; ++i) l[i] = 8;
            for (; i < 256; ++i) l[i] = 9;
            for (; i < 280; ++i) l[i] = 7;
            for (; i < 288; ++i) l[i] = 8;
            Huffman lit, dist; build(lit, l, 288);
            std::uint8_t d[30]; for (auto& x : d) x = 5; build(dist, d, 30);
            inflateCodes(br, out, maxOutput, lit, dist);
        } else if (type == 2) {
            const int nlen = br.bits(5) + 257, ndist = br.bits(5) + 1, ncode = br.bits(4) + 4;
            if (nlen > 286 || ndist > 30) fail("Bad dynamic block counts");
            static const std::uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            std::uint8_t lengths[320]{};
            for (int i = 0; i < ncode; ++i) lengths[order[i]] = static_cast<std::uint8_t>(br.bits(3));
            Huffman cl; build(cl, lengths, 19);
            int idx = 0; std::uint8_t all[320]{};
            while (idx < nlen + ndist) {
                int sym = decodeSym(br, cl);
                if (sym < 16) all[idx++] = static_cast<std::uint8_t>(sym);
                else {
                    int len = 0, rep;
                    if (sym == 16) { if (idx == 0) fail("Repeat with no previous length"); len = all[idx - 1]; rep = 3 + br.bits(2); }
                    else if (sym == 17) rep = 3 + br.bits(3);
                    else rep = 11 + br.bits(7);
                    if (idx + rep > nlen + ndist) fail("Too many code lengths");
                    while (rep--) all[idx++] = static_cast<std::uint8_t>(len);
                }
            }
            if (all[256] == 0) fail("Missing end-of-block code");
            Huffman lit, dist; build(lit, all, nlen); build(dist, all + nlen, ndist);
            inflateCodes(br, out, maxOutput, lit, dist);
        } else fail("Invalid deflate block type");
    } while (!last);
    // Adler-32 trailer
    const std::size_t tail = br.pos;
    if (tail + 4 <= br.n) {
        std::uint32_t a = 1, b = 0;
        for (auto c : out) { a = (a + c) % 65521u; b = (b + a) % 65521u; }
        const std::uint32_t want = (static_cast<std::uint32_t>(br.p[tail]) << 24) | (br.p[tail + 1] << 16) | (br.p[tail + 2] << 8) | br.p[tail + 3];
        if (((b << 16) | a) != want) fail("zlib checksum mismatch");
    }
    return out;
}

// ---------------------------------------------------------------- LZ4
namespace {
void lz4Block(const std::uint8_t* src, std::size_t n, std::vector<std::uint8_t>& out, std::size_t maxOut) {
    std::size_t i = 0;
    while (i < n) {
        const unsigned token = src[i++];
        std::size_t lit = token >> 4;
        if (lit == 15) { unsigned b; do { if (i >= n) fail("LZ4 literal length truncated"); b = src[i++]; lit += b; } while (b == 255); }
        if (lit > n - i) fail("LZ4 literals exceed block");
        if (lit > maxOut - out.size()) fail("LZ4 output exceeds size limit");
        out.insert(out.end(), src + i, src + i + lit); i += lit;
        if (i >= n) break; // final sequence carries literals only
        if (n - i < 2) fail("LZ4 offset truncated");
        const std::size_t off = src[i] | (src[i + 1] << 8); i += 2;
        if (off == 0 || off > out.size()) fail("LZ4 match offset out of range");
        std::size_t m = token & 15;
        if (m == 15) { unsigned b; do { if (i >= n) fail("LZ4 match length truncated"); b = src[i++]; m += b; } while (b == 255); }
        m += 4;
        if (m > maxOut - out.size()) fail("LZ4 output exceeds size limit");
        for (std::size_t k = 0; k < m; ++k) out.push_back(out[out.size() - off]);
    }
}
}

std::vector<std::uint8_t> lz4BlockDecode(const std::uint8_t* data, std::size_t size, std::size_t maxOutput) {
    std::vector<std::uint8_t> out; lz4Block(data, size, out, maxOutput); return out;
}

std::vector<std::uint8_t> lz4FrameDecode(const std::uint8_t* d, std::size_t n, std::size_t maxOutput) {
    std::vector<std::uint8_t> out;
    std::size_t i = 0;
    auto u32 = [&](std::size_t p) { return static_cast<std::uint32_t>(d[p]) | (static_cast<std::uint32_t>(d[p+1]) << 8) | (static_cast<std::uint32_t>(d[p+2]) << 16) | (static_cast<std::uint32_t>(d[p+3]) << 24); };
    while (i < n) {
        if (n - i < 4) fail("LZ4 frame truncated");
        const std::uint32_t magic = u32(i); i += 4;
        if ((magic & 0xfffffff0u) == 0x184d2a50u) { // skippable frame
            if (n - i < 4) fail("LZ4 skippable frame truncated");
            const std::uint32_t s = u32(i); i += 4;
            if (s > n - i) fail("LZ4 skippable frame truncated");
            i += s; continue;
        }
        if (magic != 0x184d2204u) fail("Not an LZ4 frame");
        if (n - i < 3) fail("LZ4 frame header truncated");
        const unsigned flg = d[i++]; const unsigned bd = d[i++];
        if ((flg >> 6) != 1) fail("Unsupported LZ4 frame version");
        const bool blockChecksum = flg & 0x10, hasSize = flg & 0x08, contentChecksum = flg & 0x04, dictId = flg & 1;
        const unsigned bsId = (bd >> 4) & 7;
        if (bsId < 4 || bsId > 7) fail("Invalid LZ4 block size");
        const std::size_t maxBlock = std::size_t(1) << (8 + 2 * bsId);
        std::size_t skip = (hasSize ? 8u : 0u) + (dictId ? 4u : 0u) + 1u;
        if (n - i < skip) fail("LZ4 frame header truncated");
        i += skip;
        for (;;) {
            if (n - i < 4) fail("LZ4 block header truncated");
            const std::uint32_t bs = u32(i); i += 4;
            if (bs == 0) break; // end mark
            const bool raw = bs & 0x80000000u; const std::size_t len = bs & 0x7fffffffu;
            if (len > n - i || len > (raw ? maxBlock : maxBlock + 64)) fail("LZ4 block size invalid");
            if (raw) {
                if (len > maxOutput - out.size()) fail("LZ4 output exceeds size limit");
                out.insert(out.end(), d + i, d + i + len);
            } else lz4Block(d + i, len, out, maxOutput);
            i += len;
            if (blockChecksum) { if (n - i < 4) fail("LZ4 block checksum truncated"); i += 4; }
        }
        if (contentChecksum) { if (n - i < 4) fail("LZ4 content checksum truncated"); i += 4; }
    }
    return out;
}
}
