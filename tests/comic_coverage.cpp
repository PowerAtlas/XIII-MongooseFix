#include "../source/d3d8to9/comic_coverage.inl"
#include <cassert>
#include <array>

int main()
{
    using namespace ComicCoverage;
    constexpr auto ta = 0xD1FFDB9FC226B381ull;
    constexpr auto font = 0x1E5A6A74BD2060DCull;
    constexpr auto flash = 0x1D9B78C90EA67363ull;
    constexpr unsigned pitch = 16*16+8;
    std::array<uint8_t, pitch*16> pixels;
    pixels.fill(155);
    const auto copy = pixels;
    apply(0, pixels.data(), pitch, 256, 16, true);
    assert(pixels == copy);
    apply(ta, pixels.data(), 240, 256, 16, true);
    assert(pixels == copy);
    // Flat paper with a white foreground block. Preserve pitch padding.
    for (unsigned y=0;y<16;++y)
        for (unsigned x=0;x<16;++x)
            std::memset(pixels.data()+pitch*y+x*16+2,0,6);
    auto ink = pixels.data()+pitch*8+16*8;
    ink[0]=255;
    apply(ta, pixels.data(), pitch, 256, 16, true);
    for (unsigned y=0;y<16;++y) {
        for (unsigned i=256;i<pitch;++i) assert(pixels[pitch*y+i]==155);
        for (unsigned i=0;i<16;++i) assert(!pixels[pitch*y+i]);
    }
    assert(ink[0]==255 && ink[2]==0 && ink[8]==155);
    for(unsigned i=0;i<16;++i) assert(!pixels[pitch*2+32+i]);
    // Six-alpha encoding has implicit black and white entries.
    uint8_t block[16]={80,148,static_cast<uint8_t>(6 | 7<<3 | 1<<6)};
    alpha(block, Kind::Font);
    assert((block[2]&7)==1 && ((block[2]>>3)&7)==0);
    assert((block[2]>>6)==2);
    pixels.fill(0);
    apply(flash,pixels.data(),pitch,128,16,false);
    assert(pixels[4]==255 && pixels[7]==255 && pixels[128]==0);
    uint8_t arrow[16]={178,178}, gui[16]={224,224};
    alpha(arrow, Kind::Pointer);
    alpha(gui, Kind::GuiPointer);
    for (auto c : arrow) assert(!c);
    for (auto c : gui) assert(!c);
    assert(classify(font)==Kind::Font && classify(ta)==Kind::Caption);
}
