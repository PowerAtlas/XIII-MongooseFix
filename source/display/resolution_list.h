#pragma once

// The Resolution entries of the game's Video Options page. Stock D3DDrv offers 4:3 modes from
// 640x480 to 1600x1200 only, and the display module renders at the desktop size whatever is
// picked, so the list showed one meaningless entry. These are render resolutions instead: the
// screen's aspect at fixed heights from 360 to 2160, plus the screen's own size.

#include <cctype>
#include <cstdio>
#include <optional>
#include <utility>
#include <vector>

namespace ResolutionList
{
inline constexpr int heights[] = { 360, 480, 720, 900, 1080, 1440, 2160 };

using Mode = std::pair<int, int>;

// Even widths, so the scaled target never lands on half a pixel.
inline std::vector<Mode> Ladder(int nOutputX, int nOutputY)
{
    if (nOutputX < 1 || nOutputY < 1)
    {
        nOutputX = 1920;
        nOutputY = 1080;
    }

    std::vector<Mode> modes;
    bool bOutput = false;
    for (const auto nHeight : heights)
    {
        if (!bOutput && nOutputY <= nHeight)
        {
            if (nOutputY < nHeight)
                modes.emplace_back(nOutputX, nOutputY);
            bOutput = true;
        }
        const auto nWidth = static_cast<int>((static_cast<long long>(nHeight) * nOutputX + nOutputY) / (2LL * nOutputY)) * 2;
        modes.emplace_back(nHeight == nOutputY ? nOutputX : nWidth, nHeight);
    }
    if (!bOutput)
        modes.emplace_back(nOutputX, nOutputY);
    return modes;
}

// Case-insensitive command word followed by the end or whitespace, as the engine's ParseCommand.
inline const char* Command(const char* szCmd, const char* szWord)
{
    if (!szCmd)
        return nullptr;
    while (*szCmd == ' ' || *szCmd == '\t')
        ++szCmd;
    for (; *szWord; ++szWord, ++szCmd)
        if (std::toupper(static_cast<unsigned char>(*szCmd)) != *szWord)
            return nullptr;
    if (*szCmd && *szCmd != ' ' && *szCmd != '\t')
        return nullptr;
    while (*szCmd == ' ' || *szCmd == '\t')
        ++szCmd;
    return szCmd;
}

// "1920x1080" with an optional trailing colour depth ("1920x1080x32"), as SETRES takes it.
inline std::optional<Mode> Parse(const char* szText)
{
    int nX = 0, nY = 0;
    char cSep = 0;
    if (!szText || std::sscanf(szText, "%d%c%d", &nX, &cSep, &nY) != 3 || (cSep != 'x' && cSep != 'X'))
        return std::nullopt;
    if (nX < 320 || nY < 240 || nX > 8192 || nY > 8192)
        return std::nullopt;
    return Mode{ nX, nY };
}
}
