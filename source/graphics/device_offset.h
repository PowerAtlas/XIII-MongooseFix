#pragma once

#include <stdint.h>

// UD3DRenderDevice (D3DDrv.dll): +0x66C holds the IDirect3DDevice8*.
// Shared by display, internalres, msaa and fullscreen_pass.h. Deliberately free
// of d3d9.h: the D3D8-world modules clash with the D3D9 enumerators otherwise.
inline constexpr uintptr_t renderDeviceDeviceOffset = 0x66C;
