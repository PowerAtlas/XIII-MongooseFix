#pragma once
#include <cstdint>
#include <cstring>

namespace ComicCoverage
{
enum class Kind { Other, Font, Caption, Pointer, GuiPointer, Flash, Ray };

constexpr Kind classify(uint64_t key)
{
    switch (key)
    {
    // PoliceF16, PoliceF20, console and small font. Keep the original atlas metrics.
    case 0x1E5A6A74BD2060DCull: case 0x6502812BAB80EDD7ull:
    case 0x08F909580F6F3F2Bull: case 0xABD9829F4014857Bull:
    case 0xC217D939718DBE3Eull: case 0xEA63D90D7C9A35EBull:
    case 0xBC2FEE24AED904E1ull: case 0x84CB0DC786AF9F7Cull:
        return Kind::Font;
    case 0x6C42D7C3195B5E34ull: return Kind::Pointer;
    case 0x82528F0E6C182996ull: return Kind::GuiPointer;
    // The generated lettering sheets have a partially opaque paper backing.
    case 0xD1FFDB9FC226B381ull: case 0xA3624F812F4B5A44ull:
    case 0x6248B34502848E21ull: case 0xFB712A913549A806ull:
    case 0xA0776D8728FB53F9ull: case 0x68B2388A657868C1ull:
    case 0xE9E33F7E7102F8A2ull: case 0x154213C065D16269ull:
    case 0xAE34178C825936F6ull: case 0x71DA78C85085DD92ull:
    case 0xCB071B9EAF42ACF5ull:
        return Kind::Caption;
    case 0x1D9B78C90EA67363ull: case 0x0FED4AC2BFC3CE32ull:
    case 0xED3C22CB30116ED0ull: case 0x9FAE30EEB000C711ull: return Kind::Flash;
    case 0xC102E9D573AF96FCull: case 0x8DADFD657918A296ull: return Kind::Ray;
    default: return Kind::Other;
    }
}

// Decode both BC3 alpha modes before changing coverage. Editing only the
// endpoints can reverse their order and change the interpretation of indices.
inline void alpha(uint8_t* block, Kind kind)
{
    const int a = block[0], b = block[1];
    if (a == b && (a == 255 || a == 0) && kind == Kind::Font) return;
    const int n = a > b ? 7 : 5;
    int values[8] = {a, b, 0, 0, 0, 0, 0, 255};
    for (int i = 1; i < n; ++i) values[i+1] = ((n-i)*a + i*b + n/2)/n;
    constexpr uint8_t codes[] = {1,7,6,5,4,3,2,0};
    for (int& v : values)
    {
        if (kind == Kind::Caption) v = (v - 193) * 6;
        else if (kind == Kind::Pointer) v = (v - 216) * 8;
        else if (kind == Kind::GuiPointer) v = (v - 236) * 22;
        else if (kind == Kind::Font) v = (v - 124) * 4 + 128;
        v = v < 0 ? 0 : v > 255 ? 255 : v;
        v = codes[(v * 7 + 127) / 255];
    }
    uint64_t bits = 0, result = 0;
    std::memcpy(&bits, block + 2, 6);
    bool clear = true;
    for (unsigned i = 0; i < 48; i += 3)
    {
        const auto code = values[(bits >> i) & 7];
        clear &= code == 1;
        result |= uint64_t(code) << i;
    }
    block[0] = 255;
    block[1] = 0;
    std::memcpy(block + 2, &result, 6);
    // Additive blending may sample RGB even at zero alpha.
    if (clear && kind != Kind::Font) std::memset(block, 0, 16);
}

inline void apply(uint64_t key, void* data, unsigned pitch, unsigned bytes, unsigned rows, bool bc3)
{
    const auto kind = classify(key);
    if (kind == Kind::Other || !data || pitch < bytes) return;
    if (!bc3 && kind != Kind::Flash && kind != Kind::Ray) return;
    const unsigned stride = bc3 ? 16 : 8;
    const unsigned cols = bytes / stride;
    // Preserve the filtered coverage of the smallest font levels.
    if (kind == Kind::Font && cols < 128) return;
    for (unsigned y = 0; y < rows; ++y)
    {
        auto row = static_cast<uint8_t*>(data) + size_t(y) * pitch;
        for (unsigned x = 0; x < cols; ++x)
        {
            auto block = row + x * stride;
            const bool edge = cols >= 16 && rows >= 16 &&
                (!x || !y || x+1 == cols || y+1 == rows);
            if (edge && kind != Kind::Font)
            {
                std::memset(block, 0, stride);
                if (!bc3) std::memset(block + 4, 255, 4);
            }
            else if (bc3) alpha(block, kind);
            else if (!(block[0] | block[1] | block[2] | block[3]))
                std::memset(block + 4, 255, 4);
        }
    }
}
}
