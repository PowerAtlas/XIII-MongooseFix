#pragma once

#include <d3d9.h>
#include <stdint.h>

namespace fullscreen
{
    template<class T>
    struct Reference
    {
        T* ptr = nullptr;
        Reference() = default;
        Reference(const Reference&) = delete;
        Reference& operator=(const Reference&) = delete;
        ~Reference() { if (ptr) ptr->Release(); }
    };

    // D3D9 state blocks omit the render target and depth surface. SetRenderTarget
    // also resets the viewport, so always apply the captured state last.
    template<class Device, class Surface, class Block, class Draw>
    void Run(Device* device, Surface* back, Surface* copy, Block* state, Draw draw)
    {
        Reference<Surface> target, depth;
        if (!copy || !state || FAILED(device->GetRenderTarget(0, &target.ptr)) || !target.ptr)
            return;

        const auto hr = device->GetDepthStencilSurface(&depth.ptr);
        if (FAILED(hr) && hr != D3DERR_NOTFOUND)
            return;

        // Resolve MSAA outside the scene. Nothing has changed on the device
        // until SetRenderTarget succeeds.
        if (FAILED(state->Capture())
            || FAILED(device->StretchRect(back, nullptr, copy, nullptr, D3DTEXF_NONE))
            || FAILED(device->SetRenderTarget(0, back)))
            return;

        if (SUCCEEDED(device->SetDepthStencilSurface(nullptr)) && SUCCEEDED(device->BeginScene()))
        {
            draw(device);
            device->EndScene();
        }

        device->SetRenderTarget(0, target.ptr);
        device->SetDepthStencilSurface(depth.ptr);
        state->Apply();
    }

    struct Frame
    {
        Reference<IDirect3DDevice9> device;
        Reference<IDirect3DSurface9> back;
        D3DSURFACE_DESC desc{};

        template<class Unsupported>
        bool Open(uint8_t* renderer, Unsupported unsupported)
        {
            // UD3DRenderDevice, D3DDrv.dll: +0x66C IDirect3DDevice8*.
            auto wrapper = *reinterpret_cast<IUnknown**>(renderer + 0x66C);
            if (!wrapper)
                return false;

            if (FAILED(wrapper->QueryInterface(__uuidof(IDirect3DDevice9),
                reinterpret_cast<void**>(&device.ptr))) || !device.ptr)
            {
                unsupported();
                return false;
            }

            return SUCCEEDED(device.ptr->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back.ptr))
                && back.ptr && SUCCEEDED(back.ptr->GetDesc(&desc));
        }
    };
}
