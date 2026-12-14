#pragma once
#include <cstdint>

enum class BeachMaterial { Original, Wood, Rock, Metal, GlassReflection, Water, Sky, Actor };

// Only unambiguous level-zero upload hashes from the pilot inventory.
// Shared environment maps, foam and unrecognised uploads stay untouched.
constexpr BeachMaterial MaterialFor(uint64_t hash)
{
    switch (hash)
    {
    case 0xED8C00B1C7EE24BAull:
    case 0x627911F284B5A57Bull:
    case 0xD0506527C18E3EA3ull:
    case 0xB23E6BCA58226EE3ull: return BeachMaterial::Wood;
    case 0x5AD25B497A874ABBull:
    case 0xDB66F05F17E5260Full:
    case 0x8B750672C7D4843Dull: return BeachMaterial::Rock;
    case 0x156FB4B3208358BBull: return BeachMaterial::Metal;
    case 0xE80C55B4A4FD9B00ull:
    case 0xCBDF8EEA1C44E46Eull:
    case 0xDB70D09CCEA5913Eull:
    case 0xD8D27FFDDA54C52Full: return BeachMaterial::GlassReflection;
    case 0xCE56D365E912A225ull: return BeachMaterial::Water;
    case 0xA905DE2876520870ull:
    case 0x41E30C6AC4DCEB5Bull:
    case 0x668A846AE2663163ull: return BeachMaterial::Sky;
    default: return BeachMaterial::Original;
    }
}
