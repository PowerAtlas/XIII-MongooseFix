#pragma once

#include <array>
#include <string_view>

namespace graphics_profile
{
    // Zero means Custom so installations without the key keep their own values.
    inline constexpr std::string_view key = "GraphicsProfile";
    inline constexpr std::array fields{
        "AnisotropicFiltering", "MSAA", "CRTGamma", "Shader", "TextureMax"
    };
    using Values = std::array<int, fields.size()>;
    struct Preset { const char* name; Values values; };
    inline constexpr Preset presets[] = {
        { "Custom",      {} },
        { "Classic",     { 0, 0, 0, 0,    0 } },
        { "Performance", { 2, 0, 0, 0, 2048 } },
        { "Balanced",    { 4, 0, 1, 0, 2048 } },
        { "High",        { 8, 0, 1, 8, 2048 } },
        { "Ultra",       {16, 4, 1, 8, 4096 } }
    };

    constexpr int parse(std::string_view text)
    {
        const auto end = text.find_first_of(" \t/;#\r\n");
        text = text.substr(0, end);
        for (int i = 1; i < static_cast<int>(std::size(presets)); ++i)
            if (text == presets[i].name || (text.size() == 1 && text[0] == '0' + i))
                return i;
        return 0;
    }

    constexpr int field(std::string_view name)
    {
        for (int i = 0; i < static_cast<int>(fields.size()); ++i)
            if (name == fields[i])
                return i;
        return -1;
    }

    template<class Ini>
    Values read(Ini& ini, int profile)
    {
        if (profile > 0 && profile < static_cast<int>(std::size(presets)))
            return presets[profile].values;
        Values result{16, 0, 0, 0, 0};
        for (size_t i = 0; i < result.size(); ++i)
            result[i] = ini.ReadInteger("Graphics", fields[i], result[i]);
        if (result[4] != 2048 && result[4] != 4096)
            result[4] = 0;
        return result;
    }
}
