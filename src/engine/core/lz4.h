// Opens one block of LZ4, the format of the chunks of the skins (tools/extractor/Chunks.cs). False: it is damaged, and nothing was read or written
// outside of it. https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md
#pragma once
#include <cstddef>
#include <cstring>

inline bool unpackLz4(const void* packed, size_t size, void* to, size_t whole) {
    const auto* in = static_cast<const unsigned char*>(packed);
    const unsigned char* const inEnd = in + size;
    auto* out = static_cast<unsigned char*>(to);
    unsigned char* const start = out;
    unsigned char* const outEnd = out + whole;
    const auto longer = [&](size_t& n) {  // 15 means that more follows
        if (n != 15) return true;
        for (unsigned char more = 255; more == 255; n += more) {
            if (in == inEnd) return false;
            more = *in++;
        }
        return true;
    };
    while (in < inEnd) {
        const unsigned char token = *in++;
        size_t plain = token >> 4, again = token & 15;
        if (!longer(plain) || plain > size_t(inEnd - in) || plain > size_t(outEnd - out)) return false;
        if (plain) std::memcpy(out, in, plain);
        in += plain;
        out += plain;
        if (in == inEnd) return out == outEnd;  // the last piece has nothing to repeat
        if (inEnd - in < 2) return false;
        const size_t back = in[0] | size_t(in[1]) << 8;
        in += 2;
        if (!longer(again)) return false;
        again += 4;
        if (!back || back > size_t(out - start) || again > size_t(outEnd - out)) return false;
        const unsigned char* const from = out - back;
        if (back >= again) std::memcpy(out, from, again);
        else for (size_t i = 0; i < again; i++) out[i] = from[i];  // it repeats what it is writing
        out += again;
    }
    return false;
}
