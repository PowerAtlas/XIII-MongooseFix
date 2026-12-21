"""Emit a stand-alone C++ test using the real input helpers from the modules."""
# The markers passed to section() must match source/ui/mongoosemenu.ixx and
# source/input/controller.ixx verbatim; renaming one there breaks this generator.
from pathlib import Path

src = Path(__file__).resolve().parents[1] / "source"
ui = (src / "ui/mongoosemenu.ixx").read_text()
pad = (src / "input/controller.ixx").read_text()

def section(text, start, end):
    pos = text.index(start)
    return text[pos:text.index(end, pos)]

print("""
#undef NDEBUG
#include <cstdint>
#include <cassert>
#include <cmath>
#include <algorithm>
""")
print(section(ui, "enum class Kind", "};") + "};")
print(section(ui, "struct Choice", "static constexpr Choice aDisplayMode"))
print(section(ui, "struct Rect {", "static FColour Colour"))
print(section(ui, "static bool Inside(", "// The interface updates"))
print(section(ui, "static constexpr auto fPanelX", "// A caption"))
print(section(ui, "static Rect Authored(", "static bool bMouseMoved"))
print("static bool bDirty = false;")
print(section(ui, "static Setting* pDrag", "static bool ClickPage"))
print(section(pad, "static constexpr auto nKeyJoy1 =", ";") + ";")
print(section(pad, "static uint8_t MenuKey(", "static int __fastcall NativeKeyEvent"))
print("""
int main() {
    assert(MenuKey(nKeyJoy1)==13 && MenuKey(nKeyJoy1+1)==8);
    assert(MenuKey(nKeyJoy1+8)==38 && MenuKey(nKeyJoy1+9)==40);
    assert(MenuKey(nKeyJoy1+10)==37 && MenuKey(nKeyJoy1+11)==39);
    assert(MenuKey(nKeyJoy1+12)==27 && MenuKey(nKeyJoy1+2)==0);
    assert(DeckMenuKey(0x20)==13 && DeckMenuKey('E')==8 && DeckMenuKey('W')==38);
    assert(DeckMenuKey('S')==40 && DeckMenuKey('A')==37 && DeckMenuKey('D')==39);
    assert(!DeckMenuKey('R') && !DeckMenuKey(0x0D) && !DeckMenuKey(0x1B));
    for (const Draw& d : {Draw{nullptr,1,1,nullptr,nullptr,0,0},
                          Draw{nullptr,4.5f,4.5f,nullptr,nullptr,480,0}}) {
        Setting row{};
        auto click = [&](float x) {
            return ClickDirection(d,row,100,d.fPillarX+x*d.fRatioX,115*d.fRatioY);
        };
        assert(click(385)==-1 && click(475)==1 && click(44)==0);
        row.eKind=Kind::Choice;
        assert(click(352)==-1 && click(556)==1 && click(450)==0);
        pDrag=&row;
        for(int i=-1;i<=11;++i){
            DragHud(d,d.fPillarX+(382+i*10.4f)*d.fRatioX);
            assert(row.fValue==50+std::clamp(i,0,10)*5);
        }
        assert(bDirty && row.bChanged);
    }
}
""")
