// A capability query cannot guarantee allocation. Keep the engine's original
// swap effect and lock flags for a single retry, including on a later Reset.
template<class Attempt>
static HRESULT TryPresentation(D3DPRESENT_PARAMETERS8* params, Attempt attempt)
{
    if (!params)
        return attempt();

    const auto original = *params;
    ApplyMSAA(params);
    const auto samples = params->nMultiSampleType;
    const auto hr = attempt();
    constexpr HRESULT deviceLost = static_cast<HRESULT>(0x88760868);
    if (SUCCEEDED(hr) || !samples || hr == deviceLost)
        return hr;

    LogWarn("MSAA: {}x failed (0x{:08X}), retrying without MSAA for this session", samples, static_cast<uint32_t>(hr));
    bFailed.store(true);
    *params = original;
    params->nMultiSampleType = D3DMULTISAMPLE_NONE;
    nLastApplied = 0;
    return attempt();
}
