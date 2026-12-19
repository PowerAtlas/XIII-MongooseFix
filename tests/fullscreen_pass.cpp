// Standalone Win32 test: cl /std:c++20 /EHsc tests\fullscreen_pass.cpp
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include "../source/graphics/fullscreen_pass.h"

enum class Fault { None, Target, Depth, Capture, Resolve, Bind, Detach, Begin, End };

struct Surface
{
    int refs = 0;
    void Release() { assert(refs == 1); --refs; }
};

struct Device
{
    Fault fault;
    bool hasDepth;
    Surface original, depth, back, copy;
    Surface* target = &original;
    Surface* attached = hasDepth ? &depth : nullptr;
    bool captured = false, resolved = false, scene = false;
    int draws = 0, restores = 0;
    int viewport = 37;

    HRESULT GetRenderTarget(int slot, Surface** out)
    {
        assert(slot == 0);
        if (fault == Fault::Target) return E_FAIL;
        *out = target;
        ++target->refs;
        return S_OK;
    }

    HRESULT GetDepthStencilSurface(Surface** out)
    {
        if (fault == Fault::Depth) return E_FAIL;
        if (!attached) return D3DERR_NOTFOUND;
        *out = attached;
        ++attached->refs;
        return S_OK;
    }

    HRESULT Capture()
    {
        if (fault == Fault::Capture) return E_FAIL;
        captured = true;
        return S_OK;
    }

    HRESULT StretchRect(Surface* src, RECT*, Surface* dst, RECT*, D3DTEXTUREFILTERTYPE filter)
    {
        assert(!scene && src == &back && dst == &copy && filter == D3DTEXF_NONE);
        if (fault == Fault::Resolve) return E_FAIL;
        resolved = true;
        return S_OK;
    }

    HRESULT SetRenderTarget(int slot, Surface* next)
    {
        assert(!scene && slot == 0 && captured && resolved);
        if (next == &back && fault == Fault::Bind) return E_FAIL;
        target = next;
        viewport = 0;
        return S_OK;
    }

    HRESULT SetDepthStencilSurface(Surface* next)
    {
        if (target == &back && fault == Fault::Detach) return E_FAIL;
        attached = next;
        return S_OK;
    }

    HRESULT BeginScene()
    {
        assert(!scene && target == &back && !attached);
        if (fault == Fault::Begin) return E_FAIL;
        scene = true;
        return S_OK;
    }

    HRESULT EndScene()
    {
        assert(scene);
        scene = false;
        return fault == Fault::End ? E_FAIL : S_OK;
    }

    HRESULT Apply()
    {
        assert(!scene && captured && target == &original && attached == (hasDepth ? &depth : nullptr));
        viewport = 37;
        ++restores;
        return S_OK;
    }
};

int main()
{
    const Fault faults[] = { Fault::None, Fault::Target, Fault::Depth, Fault::Capture,
        Fault::Resolve, Fault::Bind, Fault::Detach, Fault::Begin, Fault::End };
    for (auto fault : faults)
    for (int depth = 0; depth <= 1; ++depth)
    {
        Device d{ fault, depth != 0 };
        fullscreen::Run(&d, &d.back, &d.copy, &d, [](Device* dev) {
            assert(dev->scene && dev->target == &dev->back && !dev->attached);
            ++dev->draws;
        });
        assert(d.draws == (fault == Fault::None || fault == Fault::End));
        assert(d.restores == (d.draws || fault == Fault::Detach || fault == Fault::Begin));
        assert(!d.scene && d.viewport == 37 && d.target == &d.original);
        assert(d.attached == (depth ? &d.depth : nullptr));
        assert(!d.original.refs && !d.depth.refs);
    }
    puts("18 fullscreen pass cases passed");
}
