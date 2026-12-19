"""Emit a DX9 readback test. Link d3d9, d3dcompiler, user32 and kernel32.
Optional argument to the executable: the 256x256 8-bit beach sun mask.
"""
from pathlib import Path

src = (Path(__file__).resolve().parents[1] / "source/graphics/postfx.ixx").read_text()


def section(first, last):
    pos = src.index(first)
    return src[pos:src.index(last, pos)]


print(r'''
#undef NDEBUG
#include <windows.h>
#include <d3d9.h>
#include <d3dcompiler.h>
#include <cassert>
#include <atomic>
#include <cstdio>
#include <string>
#include "graphics/postfx_shaders.h"
#define CHECK(expr) assert(SUCCEEDED(expr))

constexpr int nWidth=512, nHeight=540;
std::atomic<int> nTemperature{0}, nContrast{100}, nToneCurve{0}, nGlowStrength{0}, nGlowThreshold{75};
IDirect3DTexture9 *pCopy{};
IDirect3DPixelShader9 *pShader{};
''')
print(section("struct ScreenVertex", "static std::atomic<int> nTemperature"))
print(section("static void DrawQuad", "// Called by display"))
print("static std::string source(int nWanted) {")
print(section("const int index = nWanted", "ID3DXBuffer* pCode"))
print(r'''
    return sSource;
}

int main(int argc, char **argv)
{
    _set_error_mode(_OUT_TO_STDERR);
    setvbuf(stdout,nullptr,_IONBF,0);
    BYTE sun[256*256]{};
    if (argc>1) {
        FILE* file=nullptr;
        assert(!fopen_s(&file,argv[1],"rb"));
        assert(fread(sun,1,sizeof(sun),file)==sizeof(sun) && fgetc(file)==EOF);
        fclose(file);
    } else {
        for(int y=0;y<256;y++) for(int x=0;x<256;x++)
            if((x-128)*(x-128)+(y-128)*(y-128)<100*100) sun[y*256+x]=255;
    }

    auto window=CreateWindowA("STATIC","Glow test",WS_POPUP,0,0,nWidth,nHeight,nullptr,nullptr,nullptr,nullptr);
    auto api=Direct3DCreate9(D3D_SDK_VERSION);
    assert(window && api);
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed=TRUE;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.BackBufferWidth=nWidth;
    pp.BackBufferHeight=nHeight;
    pp.BackBufferFormat=D3DFMT_X8R8G8B8;
    IDirect3DDevice9* device=nullptr;
    CHECK(api->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&device));
    CHECK(device->CreateTexture(nWidth,nHeight,1,0,pp.BackBufferFormat,D3DPOOL_MANAGED,&pCopy,nullptr));

    D3DLOCKED_RECT lock{};
    CHECK(pCopy->LockRect(0,&lock,nullptr,0));
    for(int y=0;y<nHeight;y++){
        auto row=reinterpret_cast<DWORD*>(static_cast<BYTE*>(lock.pBits)+y*lock.Pitch);
        for(int x=0;x<nWidth;x++) {
            int c=120;
            if(x<256 && y<256) c+=sun[y*256+x]*135/255;
            // Rectangular lamp, white dialogue panel and black lettering.
            if(x>=320 && x<440 && y>=150 && y<180) c=220;
            if(y>=300) c=(x%10<3)?0:255;
            row[x]=D3DCOLOR_XRGB(c,c,c);
        }
    }
    CHECK(pCopy->UnlockRect(0));
    IDirect3DSurface9 *target=nullptr,*read=nullptr;
    CHECK(device->GetRenderTarget(0,&target));
    CHECK(device->CreateOffscreenPlainSurface(nWidth,nHeight,pp.BackBufferFormat,D3DPOOL_SYSTEMMEM,&read,nullptr));
    auto render=[&](int strength,int threshold){
        nGlowStrength=strength;
        nGlowThreshold=threshold;
        const auto text=source((strength ? 1 : 2)*(nPostFXPresets+1));
        ID3DBlob* code=nullptr;
        CHECK(D3DCompile(text.data(),text.size(),"light",nullptr,nullptr,"main","ps_3_0",0,0,&code,nullptr));
        CHECK(device->CreatePixelShader(static_cast<DWORD*>(code->GetBufferPointer()),&pShader));
        code->Release();
        CHECK(device->BeginScene());
        DrawQuad(device);
        CHECK(device->EndScene());
        pShader->Release();
        CHECK(device->GetRenderTargetData(target,read));
        CHECK(read->LockRect(&lock,nullptr,D3DLOCK_READONLY));
        auto pixel=[&](int x,int y){return static_cast<BYTE*>(lock.pBits)[y*lock.Pitch+4*x];};
        int total=0;
        for(int y=0;y<256;y++) for(int x=0;x<256;x++) total+=pixel(x,y);
        for(int y=300;y<nHeight;y++) for(int x=0;x<nWidth;x++)
            assert(pixel(x,y)==(x%10<3?0:255));
        const int lamp=pixel(380,149);
        assert(pixel(500,200)==120);
        CHECK(read->UnlockRect());
        printf("strength=%d threshold=%d sun=%d lamp edge=%d\n",strength,threshold,total,lamp);
        return std::pair{total,lamp};
    };
    auto off=render(0,75),on=render(45,75),high=render(45,95);
    assert(on.first>off.first && high.first>off.first);
    assert(on.second>off.second && high.second==off.second);
    target->Release(); read->Release(); pCopy->Release();
    device->Release(); api->Release(); DestroyWindow(window);
}
''')
