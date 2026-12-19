// Fixed-function pilot. Scope changes to the draw, never the material bind:
// the engine caches its stage state. Mark only generated objects, not wrappers.
namespace {
constexpr GUID shoreTag{0x2ba6d680,0xfbaa,0x443c,{0x8e,0x73,0x21,0xd4,0xba,0x60,0xe5,0x06}};
const bool probeShore = EnvSet("MONGOOSE_SCENE_PROBE");
const bool shoreEnabled = EnvOn("MONGOOSE_SHORE");
}

void MarkShore(IDirect3DTexture9 *texture, uint64_t key)
{
    if ((!shoreEnabled && !probeShore) || !texture)
        return;
    auto kind = MaterialFor(key);
    // 0x318AB160747C9E1F also appears in tools/strand_export.py; tests/test_shared_constants.py
    // fails if the two drift apart.
    if (probeShore && (key == 0x318AB160747C9E1Full || key == 0x563DBFBF28E1A578ull))
        kind = BeachMaterial::Actor;
    if (kind != BeachMaterial::Original)
        texture->SetPrivateData(shoreTag, &kind, sizeof(kind), 0);
}

void ShoreEvidence(unsigned kind, DWORD fvf, DWORD lit, DWORD stages, bool wave, bool tinted);

class ShorePass
{
    IDirect3DDevice9 *device;
    DWORD flags{}, factor{};
    D3DMATRIX old{};
    bool wave = false, tinted = false;
public:
    explicit ShorePass(IDirect3DDevice9 *d) : device(d)
    {
        if (!shoreEnabled && !probeShore)
            return;
        IDirect3DBaseTexture9 *tex = nullptr;
        if (FAILED(d->GetTexture(0,&tex)) || !tex)
            return;
        BeachMaterial kind{};
        DWORD bytes = sizeof(kind);
        const auto hr = tex->GetPrivateData(shoreTag,&kind,&bytes);
        tex->Release();
        if (FAILED(hr) || bytes != sizeof(kind))
            return;
        if (probeShore)
        {
            DWORD fvf{}, lit{}, stage{};
            d->GetFVF(&fvf);
            d->GetRenderState(D3DRS_LIGHTING,&lit);
            d->GetTextureStageState(1,D3DTSS_COLOROP,&stage);
            ShoreEvidence(static_cast<unsigned>(kind),fvf,lit,stage,false,false);
        }
        if (!shoreEnabled || (kind != BeachMaterial::Water && kind != BeachMaterial::GlassReflection))
            return;
        IDirect3DPixelShader9 *ps = nullptr;
        if (FAILED(d->GetPixelShader(&ps)))
            return;
        if (ps)
        {
            ps->Release();
            return;
        }
        DWORD op{}, coord{}, nextOp{};
        D3DMATRIX view{};
        if (FAILED(d->GetTextureStageState(1,D3DTSS_COLOROP,&op)) || op != D3DTOP_DISABLE ||
            FAILED(d->GetTransform(D3DTS_VIEW,&view)) ||
            FAILED(d->GetTextureStageState(0,D3DTSS_TEXCOORDINDEX,&coord)) || coord != 0 ||
            FAILED(d->GetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,&flags)) ||
            (flags != D3DTTFF_DISABLE && flags != D3DTTFF_COUNT2))
            return;

        if (kind == BeachMaterial::Water && SUCCEEDED(d->GetTransform(D3DTS_TEXTURE0,&old)))
        {
            D3DMATRIX uv = old;
            if (flags == D3DTTFF_DISABLE)
            {
                uv = {};
                uv._11 = uv._22 = uv._33 = uv._44 = 1.f;
            }
            const double seconds = GetTickCount64() * .001;
            uv._31 += static_cast<float>(std::sin(seconds*.54)*.009);
            uv._32 += static_cast<float>(std::sin(seconds*.82)*.004);
            wave = SUCCEEDED(d->SetTransform(D3DTS_TEXTURE0,&uv));
            if (wave && FAILED(d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_COUNT2)))
            {
                d->SetTransform(D3DTS_TEXTURE0,&old);
                wave = false;
            }
        }

        // Preserve the original alpha and blending. The camera pitch approximates
        // incidence on a horizontal sea. Glass receives only a muted tint.
        DWORD arg1{}, arg2{}, alphaOp{}, alpha1{}, alpha2{};
        if (FAILED(d->GetTextureStageState(0,D3DTSS_COLORARG1,&arg1)) || arg1 != D3DTA_TEXTURE ||
            FAILED(d->GetTextureStageState(0,D3DTSS_COLORARG2,&arg2)) || arg2 != D3DTA_DIFFUSE ||
            FAILED(d->GetTextureStageState(0,D3DTSS_COLOROP,&op)) || op != D3DTOP_MODULATE ||
            FAILED(d->GetTextureStageState(0,D3DTSS_ALPHAOP,&alphaOp)) ||
            alphaOp == D3DTOP_BLENDFACTORALPHA || alphaOp == D3DTOP_MULTIPLYADD || alphaOp == D3DTOP_LERP ||
            FAILED(d->GetTextureStageState(0,D3DTSS_ALPHAARG1,&alpha1)) ||
            FAILED(d->GetTextureStageState(0,D3DTSS_ALPHAARG2,&alpha2)) ||
            (alpha1 & D3DTA_SELECTMASK)==D3DTA_TFACTOR || (alpha2 & D3DTA_SELECTMASK)==D3DTA_TFACTOR ||
            FAILED(d->GetRenderState(D3DRS_TEXTUREFACTOR,&factor)))
            return;
        const float grazing = 1.f - std::clamp(std::abs(view._33),0.f,1.f);
        const DWORD tint = kind == BeachMaterial::Water
            ? D3DCOLOR_ARGB(255,215,231,247) : D3DCOLOR_ARGB(255,112,124,138);
        // Keep diffuse lighting by using the previously disabled second stage.
        if (FAILED(d->GetTextureStageState(1,D3DTSS_COLORARG1,&oldArg1)) ||
            FAILED(d->GetTextureStageState(1,D3DTSS_COLORARG2,&oldArg2)) ||
            FAILED(d->GetTextureStageState(1,D3DTSS_ALPHAOP,&oldAlpha)) ||
            FAILED(d->GetTextureStageState(1,D3DTSS_ALPHAARG1,&oldAlphaArg)) ||
            FAILED(d->GetTextureStageState(2,D3DTSS_COLOROP,&nextOp)) || nextOp != D3DTOP_DISABLE ||
            FAILED(d->GetTextureStageState(1,D3DTSS_COLOROP,&oldOp)))
            return;
        const auto amount = kind == BeachMaterial::Water ? 0.045f + 0.16f*grazing*grazing : 0.08f;
        tinted = true;
        if (FAILED(d->SetRenderState(D3DRS_TEXTUREFACTOR,(tint & 0x00ffffff) | (DWORD(amount*255)<<24))) ||
            FAILED(d->SetTextureStageState(1,D3DTSS_COLORARG1,D3DTA_TFACTOR)) ||
            FAILED(d->SetTextureStageState(1,D3DTSS_COLORARG2,D3DTA_CURRENT)) ||
            FAILED(d->SetTextureStageState(1,D3DTSS_ALPHAARG1,D3DTA_CURRENT)) ||
            FAILED(d->SetTextureStageState(1,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1)) ||
            FAILED(d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_BLENDFACTORALPHA)))
            RestoreTint();
        if (probeShore)
            ShoreEvidence(static_cast<unsigned>(kind),0,0,0,wave,tinted);
    }
    ~ShorePass()
    {
        if (tinted) RestoreTint();
        if (wave)
        {
            device->SetTransform(D3DTS_TEXTURE0,&old);
            device->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,flags);
        }
    }
private:
    DWORD oldOp{}, oldArg1{}, oldArg2{}, oldAlpha{}, oldAlphaArg{};
    void RestoreTint()
    {
        device->SetTextureStageState(1,D3DTSS_COLOROP,oldOp);
        device->SetTextureStageState(1,D3DTSS_COLORARG1,oldArg1);
        device->SetTextureStageState(1,D3DTSS_COLORARG2,oldArg2);
        device->SetTextureStageState(1,D3DTSS_ALPHAOP,oldAlpha);
        device->SetTextureStageState(1,D3DTSS_ALPHAARG1,oldAlphaArg);
        device->SetRenderState(D3DRS_TEXTUREFACTOR,factor);
        tinted = false;
    }
};
