// What the pixels of a compiled program receive, read from the program itself.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct ShaderInput {
    std::string name;
    uint32_t index = 0, system = 0, place = 0;  // system: as D3D_NAME; place: the register
};

inline std::vector<ShaderInput> shaderInputs(const std::vector<char>& code) {
    std::vector<ShaderInput> r;
    const auto at = [&](size_t i) {
        uint32_t v = 0;
        if (i + 4 <= code.size()) std::memcpy(&v, code.data() + i, 4);
        return v;
    };
    if (code.size() < 32 || std::memcmp(code.data(), "DXBC", 4)) return r;
    for (uint32_t k = 0; k < at(28) && k < 64; k++) {
        const size_t part = at(32 + k * 4);
        const bool longer = part + 16 <= code.size() && !std::memcmp(code.data() + part, "ISG1", 4);
        if (!longer && (part + 16 > code.size() || std::memcmp(code.data() + part, "ISGN", 4))) continue;
        const size_t from = part + 8, size = longer ? 32 : 24;
        for (uint32_t i = 0; i < at(from) && i < 64; i++) {
            const size_t one = from + 8 + i * size + (longer ? 4 : 0);
            ShaderInput q;
            for (size_t c = from + at(one); c < code.size() && code[c]; c++) q.name += code[c];
            q.index = at(one + 4);
            q.system = at(one + 8);
            q.place = at(one + 16);
            r.push_back(std::move(q));
        }
        break;
    }
    return r;
}
