#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace ol::loader {

/*
 * Minimal, dependency-free PNG decoder for VI-Emotes wheel icons.
 * All 157 icon.png assets are non-interlaced 8-bit RGBA (256x256 or 512x512).
 * Decodes directly to RGBA and box-downsamples to `outSize x outSize` RGBA bytes.
 */
namespace png_detail {

struct BitReader {
    const uint8_t *data;
    size_t size;
    size_t bytePos = 0;
    uint32_t bitBuf = 0;
    int bitCount = 0;

    uint32_t readBits(int n) {
        while (bitCount < n && bytePos < size) {
            bitBuf |= static_cast<uint32_t>(data[bytePos++]) << bitCount;
            bitCount += 8;
        }
        if (bitCount < n) {
            return 0;
        }
        const uint32_t val = bitBuf & ((1U << n) - 1U);
        bitBuf >>= n;
        bitCount -= n;
        return val;
    }

    void alignByte() {
        bitBuf = 0;
        bitCount = 0;
    }

    bool readBytes(uint8_t *out, size_t n) {
        alignByte();
        if (bytePos + n > size) {
            return false;
        }
        std::memcpy(out, data + bytePos, n);
        bytePos += n;
        return true;
    }
};

struct HuffTable {
    static constexpr int kMaxBits = 15;
    int counts[kMaxBits + 1] = {};
    int symbols[288] = {};
    int maxSym = 0;

    bool build(const int *lengths, int numSyms) {
        std::memset(counts, 0, sizeof counts);
        maxSym = numSyms;
        for (int i = 0; i < numSyms; ++i) {
            if (lengths[i] < 0 || lengths[i] > kMaxBits) {
                return false;
            }
            counts[lengths[i]]++;
        }
        if (counts[0] == numSyms) {
            return true;
        }
        int offsets[kMaxBits + 1] = {};
        int sum = 0;
        for (int b = 1; b <= kMaxBits; ++b) {
            offsets[b] = sum;
            sum += counts[b];
        }
        for (int i = 0; i < numSyms; ++i) {
            if (lengths[i] > 0) {
                symbols[offsets[lengths[i]]++] = i;
            }
        }
        return true;
    }

    int decode(BitReader &br) const {
        int code = 0;
        int first = 0;
        int index = 0;
        for (int len = 1; len <= kMaxBits; ++len) {
            code |= static_cast<int>(br.readBits(1));
            const int count = counts[len];
            if (code - count < first) {
                const int pos = index + (code - first);
                return (pos >= 0 && pos < maxSym) ? symbols[pos] : -1;
            }
            index += count;
            first = (first + count) << 1;
            code <<= 1;
        }
        return -1;
    }
};

inline bool inflateZlib(const uint8_t *src, size_t srcSize, std::vector<uint8_t> &out) {
    if (srcSize < 6) {
        return false;
    }
    const uint8_t cmf = src[0];
    const uint8_t flg = src[1];
    if ((cmf & 0x0f) != 8 || (((static_cast<unsigned>(cmf) << 8) | flg) % 31U) != 0 || (flg & 0x20) != 0) {
        return false;
    }
    BitReader br{src + 2, srcSize - 6};
    static constexpr int kLenBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11, 13, 15, 17, 19, 23, 27,
                                         31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static constexpr int kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                          2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static constexpr int kDistBase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,
                                          33,  49,  65,  97,  129, 193,  257,  385,  513,  769,
                                          1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static constexpr int kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
                                           6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    static constexpr int kClOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

    out.clear();
    int bfinal = 0;
    do {
        bfinal = static_cast<int>(br.readBits(1));
        const int btype = static_cast<int>(br.readBits(2));
        if (btype == 0) {
            uint8_t hdr[4];
            if (!br.readBytes(hdr, 4)) {
                return false;
            }
            const uint16_t len = static_cast<uint16_t>(hdr[0] | (hdr[1] << 8));
            const uint16_t nlen = static_cast<uint16_t>(hdr[2] | (hdr[3] << 8));
            if ((len ^ nlen) != 0xffffU) {
                return false;
            }
            const size_t old = out.size();
            out.resize(old + len);
            if (!br.readBytes(out.data() + old, len)) {
                return false;
            }
        } else if (btype == 1 || btype == 2) {
            HuffTable litLen;
            HuffTable dist;
            if (btype == 1) {
                int ll[288];
                int dl[32];
                for (int i = 0; i <= 143; ++i) ll[i] = 8;
                for (int i = 144; i <= 255; ++i) ll[i] = 9;
                for (int i = 256; i <= 279; ++i) ll[i] = 7;
                for (int i = 280; i <= 287; ++i) ll[i] = 8;
                for (int i = 0; i < 32; ++i) dl[i] = 5;
                if (!litLen.build(ll, 288) || !dist.build(dl, 32)) {
                    return false;
                }
            } else {
                const int hlit = static_cast<int>(br.readBits(5)) + 257;
                const int hdist = static_cast<int>(br.readBits(5)) + 1;
                const int hclen = static_cast<int>(br.readBits(4)) + 4;
                if (hlit > 286 || hdist > 30) {
                    return false;
                }
                int clLen[19] = {};
                for (int i = 0; i < hclen; ++i) {
                    clLen[kClOrder[i]] = static_cast<int>(br.readBits(3));
                }
                HuffTable cl;
                if (!cl.build(clLen, 19)) {
                    return false;
                }
                int lengths[320] = {};
                const int total = hlit + hdist;
                int i = 0;
                while (i < total) {
                    const int sym = cl.decode(br);
                    if (sym < 0) {
                        return false;
                    }
                    if (sym < 16) {
                        lengths[i++] = sym;
                    } else if (sym == 16) {
                        if (i == 0) return false;
                        const int rep = static_cast<int>(br.readBits(2)) + 3;
                        const int prev = lengths[i - 1];
                        for (int r = 0; r < rep && i < total; ++r) lengths[i++] = prev;
                    } else if (sym == 17) {
                        const int rep = static_cast<int>(br.readBits(3)) + 3;
                        for (int r = 0; r < rep && i < total; ++r) lengths[i++] = 0;
                    } else if (sym == 18) {
                        const int rep = static_cast<int>(br.readBits(7)) + 11;
                        for (int r = 0; r < rep && i < total; ++r) lengths[i++] = 0;
                    } else {
                        return false;
                    }
                }
                if (!litLen.build(lengths, hlit) || !dist.build(lengths + hlit, hdist)) {
                    return false;
                }
            }
            for (;;) {
                const int sym = litLen.decode(br);
                if (sym < 0) {
                    return false;
                }
                if (sym < 256) {
                    out.push_back(static_cast<uint8_t>(sym));
                } else if (sym == 256) {
                    break;
                } else {
                    const int li = sym - 257;
                    if (li < 0 || li >= 29) return false;
                    const int len = kLenBase[li] + static_cast<int>(br.readBits(kLenExtra[li]));
                    const int di = dist.decode(br);
                    if (di < 0 || di >= 30) return false;
                    const int d = kDistBase[di] + static_cast<int>(br.readBits(kDistExtra[di]));
                    if (d <= 0 || static_cast<size_t>(d) > out.size()) return false;
                    for (int k = 0; k < len; ++k) {
                        out.push_back(out[out.size() - static_cast<size_t>(d)]);
                    }
                }
                if (out.size() > 8U * 1024U * 1024U) {
                    return false;
                }
            }
        } else {
            return false;
        }
    } while (!bfinal);
    return true;
}

inline uint8_t paeth(uint8_t a, uint8_t b, uint8_t c) {
    const int p = static_cast<int>(a) + static_cast<int>(b) - static_cast<int>(c);
    const int pa = p >= a ? p - a : a - p;
    const int pb = p >= b ? p - b : b - p;
    const int pc = p >= c ? p - c : c - p;
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

inline uint32_t readBE32(const uint8_t *p) {
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

} // namespace png_detail

inline bool decodePngIconRgba(const char *path, uint8_t *outRgba, uint32_t outSize) {
    FILE *file = std::fopen(path, "rb");
    if (!file) {
        return false;
    }
    std::fseek(file, 0, SEEK_END);
    const long len = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    if (len < 33 || len > 4 * 1024 * 1024) {
        std::fclose(file);
        return false;
    }
    std::vector<uint8_t> data(static_cast<size_t>(len));
    const size_t got = std::fread(data.data(), 1, data.size(), file);
    std::fclose(file);
    if (got != data.size()) {
        return false;
    }
    static constexpr uint8_t kSig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    if (std::memcmp(data.data(), kSig, 8) != 0) {
        return false;
    }

    uint32_t w = 0;
    uint32_t h = 0;
    uint8_t bd = 0;
    uint8_t ct = 0;
    uint8_t il = 0;
    std::vector<uint8_t> idat;
    size_t pos = 8;
    while (pos + 12 <= data.size()) {
        const uint32_t clen = png_detail::readBE32(data.data() + pos);
        const char *type = reinterpret_cast<const char *>(data.data() + pos + 4);
        if (pos + 12 + clen > data.size()) {
            return false;
        }
        const uint8_t *body = data.data() + pos + 8;
        if (std::memcmp(type, "IHDR", 4) == 0 && clen >= 13) {
            w = png_detail::readBE32(body);
            h = png_detail::readBE32(body + 4);
            bd = body[8];
            ct = body[9];
            il = body[12];
        } else if (std::memcmp(type, "IDAT", 4) == 0) {
            idat.insert(idat.end(), body, body + clen);
        } else if (std::memcmp(type, "IEND", 4) == 0) {
            break;
        }
        pos += 12 + clen;
    }
    if (w == 0 || h == 0 || w > 1024 || h > 1024 || bd != 8 || ct != 6 || il != 0 || idat.empty()) {
        return false;
    }

    std::vector<uint8_t> raw;
    if (!png_detail::inflateZlib(idat.data(), idat.size(), raw)) {
        return false;
    }
    const size_t stride = static_cast<size_t>(w) * 4U;
    if (raw.size() < static_cast<size_t>(h) * (stride + 1U)) {
        return false;
    }
    std::vector<uint8_t> rgba(static_cast<size_t>(h) * stride);
    for (uint32_t y = 0; y < h; ++y) {
        const uint8_t *src = raw.data() + static_cast<size_t>(y) * (stride + 1U);
        const uint8_t filter = src[0];
        src += 1;
        uint8_t *dst = rgba.data() + static_cast<size_t>(y) * stride;
        const uint8_t *prev = y > 0 ? rgba.data() + static_cast<size_t>(y - 1) * stride : nullptr;
        for (size_t x = 0; x < stride; ++x) {
            const uint8_t a = x >= 4 ? dst[x - 4] : 0;
            const uint8_t b = prev ? prev[x] : 0;
            const uint8_t c = (prev && x >= 4) ? prev[x - 4] : 0;
            uint8_t v = src[x];
            switch (filter) {
            case 0: break;
            case 1: v = static_cast<uint8_t>(v + a); break;
            case 2: v = static_cast<uint8_t>(v + b); break;
            case 3: v = static_cast<uint8_t>(v + ((static_cast<int>(a) + b) >> 1)); break;
            case 4: v = static_cast<uint8_t>(v + png_detail::paeth(a, b, c)); break;
            default: return false;
            }
            dst[x] = v;
        }
    }

    /* Box-average downsample to outSize x outSize RGBA. */
    for (uint32_t dy = 0; dy < outSize; ++dy) {
        const uint32_t y0 = (dy * h) / outSize;
        const uint32_t y1 = std::max(y0 + 1, ((dy + 1) * h) / outSize);
        for (uint32_t dx = 0; dx < outSize; ++dx) {
            const uint32_t x0 = (dx * w) / outSize;
            const uint32_t x1 = std::max(x0 + 1, ((dx + 1) * w) / outSize);
            uint32_t r = 0, g = 0, b = 0, a = 0, cnt = 0;
            for (uint32_t sy = y0; sy < y1; ++sy) {
                for (uint32_t sx = x0; sx < x1; ++sx) {
                    const uint8_t *p = rgba.data() + (static_cast<size_t>(sy) * w + sx) * 4U;
                    r += p[0]; g += p[1]; b += p[2]; a += p[3];
                    ++cnt;
                }
            }
            uint8_t *o = outRgba + (static_cast<size_t>(dy) * outSize + dx) * 4U;
            o[0] = static_cast<uint8_t>(r / cnt);
            o[1] = static_cast<uint8_t>(g / cnt);
            o[2] = static_cast<uint8_t>(b / cnt);
            o[3] = static_cast<uint8_t>(a / cnt);
        }
    }
    return true;
}

} // namespace ol::loader
