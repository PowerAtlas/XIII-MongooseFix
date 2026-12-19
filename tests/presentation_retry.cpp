#ifdef NDEBUG
#undef NDEBUG
#endif
#include <windows.h>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>

struct D3DPRESENT_PARAMETERS8
{
    uint32_t nMultiSampleType = 0, flags = 1, swap = 3, width = 640;
};
constexpr uint32_t D3DMULTISAMPLE_NONE = 0;
static std::atomic<bool> bFailed = false;
static int nLastApplied = 0;
static void LogWarn(const char*, uint32_t, uint32_t) {}
static void ApplyMSAA(D3DPRESENT_PARAMETERS8* params)
{
    if (!bFailed)
    {
        nLastApplied = params->nMultiSampleType = 4;
        params->flags = 0;
        params->swap = 1;
    }
}
#include "../source/graphics/presentation_retry.inl"

int main()
{
    D3DPRESENT_PARAMETERS8 params{};
    int calls = 0;
    auto hr = TryPresentation(&params, [&] {
        if (++calls == 1)
        {
            assert(params.nMultiSampleType == 4 && !params.flags);
            params.width = 0;
            return E_OUTOFMEMORY;
        }
        assert(params.width == 640 && params.flags == 1 && params.swap == 3 && !params.nMultiSampleType);
        return S_OK;
    });
    assert(hr == S_OK && calls == 2 && bFailed && !nLastApplied);
    calls = 0;
    assert(TryPresentation(&params, [&] { ++calls; return E_FAIL; }) == E_FAIL && calls == 1);
    bFailed = false;
    calls = 0;
    constexpr HRESULT lost = static_cast<HRESULT>(0x88760868);
    assert(TryPresentation(&params, [&] { ++calls; return lost; }) == lost && calls == 1 && !bFailed);
    assert(TryPresentation(&params, [] { return S_OK; }) == S_OK && nLastApplied == 4);
    calls = 0;
    assert(TryPresentation(&params, [&] { ++calls; return E_FAIL; }) == E_FAIL && calls == 2);
    puts("MSAA retry tests passed");
}
