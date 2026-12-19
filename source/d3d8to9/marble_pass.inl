// A soft reflected ceiling light for the two generated Winslow marble tiles.
// The small environment map lives with the cached tile, including on reset.
namespace {
constexpr GUID marbleMap{0x6918e85e,0x4432,0x467c,{0x8c,0x73,0x21,0xd4,0xba,0x60,0xe5,0x02}};
thread_local bool marbleBound = false;
}
void SetMarbleCandidate(bool enabled) { marbleBound = enabled; }

void MakeMarbleMap(IDirect3DDevice9* d, IDirect3DTexture9* tile)
{
    IDirect3DTexture9* env = nullptr;
    if (!tile || FAILED(d->CreateTexture(64,64,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&env,nullptr)))
        return;
    D3DLOCKED_RECT lock{};
    if (SUCCEEDED(env->LockRect(0,&lock,nullptr,0)))
    {
        for (int y=0;y<64;++y)
        {
            auto row = reinterpret_cast<DWORD*>(static_cast<BYTE*>(lock.pBits)+y*lock.Pitch);
            for (int x=0;x<64;++x)
            {
                const float u = (std::abs(x-31.5f)-13.f)/6.f;
                const float v = (y-27.f)/16.f;
                const auto a = static_cast<DWORD>(9.f*std::exp(-u*u-v*v)+.5f);
                row[x] = (a<<24) | 0x00fff2d6;
            }
        }
        if (SUCCEEDED(env->UnlockRect(0)))
            tile->SetPrivateData(marbleMap,env,sizeof(IUnknown*),D3DSPD_IUNKNOWN);
    }
    env->Release();
}

class MarblePass
{
    static constexpr D3DTEXTURESTAGESTATETYPE fields[] = {D3DTSS_COLOROP,D3DTSS_COLORARG1,
        D3DTSS_COLORARG2,D3DTSS_ALPHAOP,D3DTSS_ALPHAARG1,D3DTSS_TEXCOORDINDEX,D3DTSS_TEXTURETRANSFORMFLAGS};
    IDirect3DDevice9* active{};
    IDirect3DBaseTexture9* saved{};
    D3DMATRIX transform{};
    DWORD state[7]{};
public:
    explicit MarblePass(IDirect3DDevice9* d)
    {
        if (!marbleBound) return;
        DWORD fvf{},blend{};
        if (FAILED(d->GetFVF(&fvf)) || !fvf || (fvf & D3DFVF_XYZRHW) ||
            FAILED(d->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend)) || blend) return;
        IDirect3DPixelShader9* shader{};
        if (FAILED(d->GetPixelShader(&shader))) return;
        if (shader) { shader->Release(); return; }
        DWORD stage=1;
        for (;stage<7;++stage) {
            if (FAILED(d->GetTextureStageState(stage,D3DTSS_COLOROP,&state[0]))) return;
            if (state[0]==D3DTOP_DISABLE) break;
        }
        DWORD next{};
        if (stage>=7 || FAILED(d->GetTextureStageState(stage+1,D3DTSS_COLOROP,&next)) ||
            next!=D3DTOP_DISABLE) return;
        for (int i=1;i<7;++i)
            if (FAILED(d->GetTextureStageState(stage,fields[i],&state[i]))) return;
        const auto matrix = static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0+stage);
        if (FAILED(d->GetTransform(matrix,&transform))) return;
        IDirect3DBaseTexture9 *base{},*env{};
        if (FAILED(d->GetTexture(0,&base)) || !base) return;
        DWORD size=sizeof(env);
        auto hr=base->GetPrivateData(marbleMap,&env,&size);
        base->Release();
        if (FAILED(hr) || !env) return;
        if (FAILED(d->GetTexture(stage,&saved))) { env->Release(); return; }
        slot=stage;
        active=d;
        D3DMATRIX uv{};
        const bool normal=(fvf & D3DFVF_NORMAL)!=0;
        uv._11=.45f; uv._22=-.45f;
        uv._31=uv._32=.5f; uv._33=uv._44=1.f;
        if (normal) { uv._31=uv._32=0.f; uv._41=uv._42=.5f; }
        const DWORD values[]={D3DTOP_BLENDTEXTUREALPHA,D3DTA_TEXTURE,D3DTA_CURRENT,
            D3DTOP_SELECTARG1,D3DTA_CURRENT,normal?D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR:D3DTSS_TCI_CAMERASPACEPOSITION,
            normal?DWORD(D3DTTFF_COUNT2):DWORD(D3DTTFF_COUNT3|D3DTTFF_PROJECTED)};
        hr=d->SetTexture(stage,env);
        env->Release();
        if (FAILED(hr) || FAILED(d->SetTransform(matrix,&uv))) { restore(); return; }
        for (int i=6;i>=0;--i)
            if (FAILED(d->SetTextureStageState(stage,fields[i],values[i]))) { restore(); return; }
    }
    ~MarblePass() { restore(); }
private:
    DWORD slot{};
    void restore()
    {
        if (!active) return;
        for (int i=0;i<7;++i) active->SetTextureStageState(slot,fields[i],state[i]);
        active->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0+slot),&transform);
        active->SetTexture(slot,saved);
        if (saved) saved->Release();
        active=nullptr;
    }
};
