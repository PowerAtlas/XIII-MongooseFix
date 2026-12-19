"""Generate Win32 integration test of the actual menu event path, with a virtual canvas."""
# The markers passed to emit() must match source/ui/mongoosemenu.ixx and
# source/input/controller.ixx verbatim; renaming one there breaks this generator.
from pathlib import Path

src = Path(__file__).resolve().parents[1] / "source"
ui = (src / "ui/mongoosemenu.ixx").read_text()
pad = (src / "input/controller.ixx").read_text()


def emit(start, end, source=ui):
    pos = source.index(start)
    print(source[pos:source.index(end, pos)].replace('export bool ', 'bool '))


print(r"""
#define NOMINMAX
#undef NDEBUG
#include <cassert>
#include <algorithm>
#include <fstream>
#include <vector>
#include <cmath>
#include <IniReader.h>
#include <graphics/profiles.h>
bool CanSwitchOverlays() { return true; }
const char* GalleryTitle(int) { return ""; }
int GalleryCount() {return 6;}
bool follow=true, failChoice=false;
int chosen=0;
bool GalleryFollow() {return follow;}
int GallerySelected() {return chosen;}
bool GalleryUnlocked(int id) {return id<5;}
bool GalleryChoose(bool mode,int id) {
    if (failChoice) return false;
    follow=mode;
    chosen=id;
    return true;
}
""")
emit("enum class Kind", "static void ReadOutputSize")
emit("static constexpr auto nScaleStep", "// Drawing\n")
emit("struct Rect {", "static FColour Colour")
emit("static bool Inside(", "// The interface updates")
emit("static constexpr auto fPanelX", "static bool bMouseMoved")
emit("static float fOwnX", "static void ReadMouse")
print(r"""
Draw lastDraw{};
Rect lastButton{};
float mouseX, mouseY;
void* RootWindow(void* canvas) { return canvas; }
void MousePosition(void*,float& x,float& y){x=mouseX;y=mouseY;}
void ReadMouse(void* p,float& x,float& y){MousePosition(p,x,y);}
bool bOnHost=true,bOnPause=false,bButtonFocused=false,bButtonKeyFocus=false;
""")
gallery = (src / "ui/gallery.inl").read_text()
emit("static Setting* galleryRow", "static void DrawGallery", gallery)
print(gallery[gallery.index("static bool GalleryKey"):])
print(r"""
enum class Focus { Top, Bottom };
Focus FocusPosition(void*) {return Focus::Bottom;}
void* FocusedControl(void*){return nullptr;}
void Dim(void*,void*,bool){}
enum Sound {szSoundCursor,szSoundAccept,szSoundCancel};
void PlaySound(void*,Sound){}
""")
emit("static Setting* pDrag", "// The tick the menus")
emit("static void FollowFocus", "static int __fastcall KeyEvent")
emit("static constexpr auto nKeyJoy1 =", "static constexpr auto nInputActionPress",pad)
emit("static uint8_t MenuKey(", "static int __fastcall NativeKeyEvent",pad)
print(r"""
int main(){
    BuildEntries();
    for(float scale : {1.f,4.5f}){
        float pillar = scale==1 ? 0.f : 480.f;
        lastDraw={&mouseX,scale,scale,nullptr,nullptr,pillar,0};
        for(int mode=0;mode<3;mode++){
            std::ofstream(IniPath()) << "[Graphics]\nGraphicsProfile = 2\n";
            auto key=[&](int keyboard,int joy){
                bool ok = mode==1 ? MongooseMenuPadKey(MenuKey(nKeyJoy1+joy),1)
                                  : HandleKey(lastDraw.pCanvas,keyboard,1,0);
                assert(ok);
            };
            for(int save=0;save<=1;save++){
                key(40,9); key(13,0);
                assert(bPageOpen);
                if(mode==2){
                    mouseX=pillar+560*scale;
                    mouseY=313*scale;
                    key(1,0);
                }else{
                    for(int i=0;i<5;i++) key(40,9);
                    key(39,11);
                }
                assert(bDirty);
                if(save) key(13,0);
                key(27,1);
                assert(!bPageOpen);
                assert(CIniReader("").ReadInteger("Graphics","GraphicsProfile",-1)==(save?3:2));
            }
        }
    }
    fOutputW=1920;
    fOutputH=1080;
    auto row=[](std::string_view key)->Setting& {
        for(auto& s : aSettings) if(s.szKey==key) return s;
        std::abort();
    };
    for(auto fields : {"", "InternalResolutionX = 0\n", "InternalResolutionY = 0\n"}) {
        std::ofstream(IniPath()) << "[Display]\n" << fields << "[Graphics]\nShader = 0\n";
        LoadValues();
        auto& scale = row("InternalResolutionX");
        Step(scale,-1);
        bDirty=true;
        assert(SaveValues());
        LoadValues();
        assert(scale.fValue == 90);
        CIniReader ini("");
        assert(ini.ReadInteger("Display","InternalResolutionX",0)==1728);
        assert(ini.ReadInteger("Display","InternalResolutionY",0)==972);
    }
    auto& shader = row("Shader");
    Step(shader,1);
    bDirty=true;
    auto tmp=IniPath();
    tmp+=".tmp";
    assert(std::filesystem::create_directory(tmp));
    assert(!SaveValues() && bSaveFailed && bDirty && shader.bChanged);
    assert(CIniReader("").ReadInteger("Graphics","Shader",-1)==0);
    assert(std::filesystem::remove(tmp));
    assert(SaveValues() && !bSaveFailed && !bDirty && !shader.bChanged);
    LoadValues();
    assert(shader.fValue==1);
    auto& background = row("ProfileBackground");
    for (bool cancel : {true,false}) {
        OpenGallery(background,true);
        galleryFocus=5;
        assert(GalleryKey(0x0D,0,0) && !chosen && galleryRow);
        galleryFocus=3;
        failChoice=true;
        assert(GalleryKey(0x0D,0,0) && bSaveFailed && galleryRow);
        failChoice=false;
        assert(GalleryKey(cancel ? 0x1B : 0x0D,0,0));
        assert(!bSaveFailed && !bDirty && !bPageOpen && !galleryRow);
        assert(chosen==(cancel ? 0 : 3));
    }
    OpenGallery(background,true);
    assert(!follow && GalleryKey(0x54,0,0) && follow);
    puts("12 input cases, legacy scale keys, save retry and gallery retry/cancel passed");
}
""")
