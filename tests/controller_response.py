"""Compile the actual analog decoder into a Windows regression test."""
from pathlib import Path
src=(Path(__file__).resolve().parents[1]/'source/input/controller.ixx').read_text()
print(r'''
#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#include <cassert>
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <cmath>
''')
print(src[src.index('struct PadState'):src.index('static std::mutex mutexPad')])
print(src[src.index('static constexpr WORD aButtons'):src.index('// Measured: an axis')])
print(src[src.index('static PadState DecodePad(const XINPUT_GAMEPAD& pad)\n{'):src.index('static void FeedPad')])
print(r'''
int main(){
    XINPUT_GAMEPAD p{};
    p.sThumbRX=p.sThumbLX=4000;
    auto s=DecodePad(p);
    assert(!s.fLeftX && !s.fRightX);
    p.sThumbRX=p.sThumbLX=6500;
    s=DecodePad(p);
    assert(!s.fLeftX && s.fRightX>0);
    float previous=0;
    for(int i=0;i<32768;i++){
        p.sThumbRX=p.sThumbLX=static_cast<SHORT>(i);
        s=DecodePad(p);
        assert(s.fRightX>=previous && s.fRightX<=1.00001f);
        previous=s.fRightX;
    }
    assert(s.fLeftX>0.999f && s.fRightX>0.999f);
    p.sThumbRY=-32768;
    s=DecodePad(p);
    assert(std::abs(s.fRightY+s.fRightX)<0.001f);
    assert(std::abs(std::hypot(s.fRightX,s.fRightY)-1)<0.001f);
}
''')
