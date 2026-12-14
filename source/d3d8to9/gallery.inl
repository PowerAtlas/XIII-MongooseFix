// Included by hd_textures.cpp so the same validated DDS reader serves both
// the four profile quadrants and the small preview textures.
namespace {
constexpr uint64_t profileParts[] = {
    0x6367723FF48FCE3AULL, 0x7C4E9D7208283378ULL,
    0x8017A343F00F4B6EULL, 0xFB6D0ED1A4F7C5B8ULL
};
std::wstring galleryRoot, galleryOriginal;
std::vector<std::string> galleryNames;
std::atomic<int> selectedBackground{0};
IDirect3DDevice9 *galleryDevice = nullptr;
IDirect3DTexture9 *profileImages[4]{};
int currentBackground = -1;
std::unordered_map<int,IDirect3DTexture9*> previews;
struct Preview { int index; float x,y,w,h,mx,my; };
std::vector<Preview> queued;

int ProfilePart(uint64_t hash)
{
    if (!galleryNames.empty())
        for (int i=0; i<4; ++i)
            if (profileParts[i]==hash)
                return i;
    return -1;
}

void CheckGalleryDevice(IDirect3DDevice9 *device)
{
    if (device == galleryDevice)
        return;
    for (auto& [id,tex] : previews)
        if (tex) tex->Release();
    previews.clear();
    for (auto& tex : profileImages)
    {
        if (tex) tex->Release();
        tex = nullptr;
    }
    galleryDevice = device;
    currentBackground = -1;
}

HRESULT BindProfile(IDirect3DDevice9 *device, DWORD stage, int part, IDirect3DTexture9 *original)
{
    CheckGalleryDevice(device);
    int id = selectedBackground.load();
    if (id < 0 || id >= GalleryCount())
        id = 0;
    if (currentBackground != id)
    {
        currentBackground = id;
        for (auto& tex : profileImages)
        {
            if (tex) tex->Release();
            tex = nullptr;
        }
        if (id > 0)
        {
            const auto dir = galleryRoot + std::to_wstring(id) + L"/";
            for (int i=0; i<4; ++i)
            {
                profileImages[i] = LoadDDS(device, dir + std::to_wstring(i+1) + L".dds");
                if (!profileImages[i])
                {
                    Log("Profile: incomplete image %d, using original", id);
                    for (auto& tex : profileImages)
                    {
                        if (tex) tex->Release();
                        tex = nullptr;
                    }
                    break;
                }
            }
        }
        Log("Profile: selected %d", id);
    }
    return device->SetTexture(stage, profileImages[part] ? profileImages[part] : original);
}
}

void ConfigureGallery(const std::wstring &system)
{
    galleryRoot = system + L"/plugins/Backgrounds/";
    galleryOriginal = system + L"/../TexturesAI/HD/";
    std::ifstream in{std::filesystem::path(galleryRoot + L"index.txt")};
    std::string name;
    while (galleryNames.size() < 1000 && std::getline(in, name))
    {
        if (name.empty() || name.size() > 19 || name.find('%') != std::string::npos)
            break;
        galleryNames.push_back(name);
    }
    if (galleryNames.size() < 2)
        galleryNames.clear();
    Log("Profile: %d gallery entries", GalleryCount());
}

int GalleryCount() { return static_cast<int>(galleryNames.size()); }
const char *GalleryTitle(int i)
{
    return i >= 0 && i < GalleryCount() ? galleryNames[i].c_str() : "Original";
}
void SelectBackground(int i) { selectedBackground.store(i); }

void GalleryPreview(int i, float x, float y, float w, float h, float mx, float my)
{
    if (queued.size() < 6)
        queued.push_back({i,x,y,w,h,mx,my});
}

void PresentGallery(IDirect3DDevice9 *dev)
{
    if (queued.empty()) return;
    std::vector<Preview> page;
    page.swap(queued);
    CheckGalleryDevice(dev);
    IDirect3DSurface9 *target = nullptr;
    if (FAILED(dev->GetRenderTarget(0, &target))) return;
    D3DSURFACE_DESC desc{};
    target->GetDesc(&desc);
    target->Release();
    IDirect3DStateBlock9 *state = nullptr;
    if (FAILED(dev->CreateStateBlock(D3DSBT_ALL,&state))) return;
    D3DVIEWPORT9 vp{0,0,desc.Width,desc.Height,0,1};
    dev->SetViewport(&vp);
    dev->SetPixelShader(nullptr);
    dev->SetVertexShader(nullptr);
    dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    for (auto rs : {D3DRS_ZENABLE,D3DRS_ALPHABLENDENABLE,D3DRS_ALPHATESTENABLE,D3DRS_FOGENABLE,
        D3DRS_LIGHTING,D3DRS_STENCILENABLE,D3DRS_SCISSORTESTENABLE,D3DRS_SRGBWRITEENABLE})
        dev->SetRenderState(rs, FALSE);
    dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    dev->SetRenderState(D3DRS_COLORWRITEENABLE,15);
    dev->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);
    dev->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
    dev->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
    dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    dev->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_DISABLE);
    dev->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    dev->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
    dev->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
    dev->SetSamplerState(0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
    struct Vertex { float x,y,z,rhw; DWORD color; float u,v; };
    auto quad = [&](float x,float y,float w,float h,DWORD color,float top=0,float bottom=1)
    {
        x = x*desc.Width-0.5f; y = y*desc.Height-0.5f;
        w *= desc.Width; h *= desc.Height;
        const Vertex v[]={{x,y,0,1,color,0,top},{x+w,y,0,1,color,1,top},
            {x,y+h,0,1,color,0,bottom},{x+w,y+h,0,1,color,1,bottom}};
        dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,v,sizeof(Vertex));
    };
    for (auto& p : page)
    {
        int count = p.index ? 1 : 4;
        for (int i=0; i<count; ++i)
        {
            const int key = p.index ? p.index : -1-i;
            if (!previews.count(key))
            {
                wchar_t file[32];
                swprintf_s(file, L"%016llX.dds", static_cast<unsigned long long>(profileParts[i]));
                auto path = p.index ? galleryRoot + std::to_wstring(p.index) + L"/preview.dds" : galleryOriginal + file;
                if (p.index == PauseBanner)
                    path = galleryRoot + L"pause.dds";
                previews[key] = LoadDDS(dev,path);
            }
            if (!previews[key]) continue;
            dev->SetTexture(0,previews[key]);
            if (p.index == PauseBanner)
            {
                const float span = (std::min)(1.0f, p.h*desc.Height*4.0f/(3.0f*desc.Width));
                quad(p.x,p.y,p.w,p.h,0xffffffff,0.5f-span*0.5f,0.5f+span*0.5f);
            }
            else if (p.index) quad(p.x,p.y,p.w,p.h,0xffffffff);
            else quad(p.x+p.w*0.5f*(i%2),p.y+p.h*0.5f*(i/2),p.w*0.5f,p.h*0.5f,0xffffffff);
        }
        // The game cursor is drawn before EndScene. Keep its hotspot visible over a thumbnail.
        if (p.mx>=p.x && p.mx<p.x+p.w && p.my>=p.y && p.my<p.y+p.h)
        {
            dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
            for (int r : {6,4})
                quad(p.mx-r*desc.Height/(480.0f*desc.Width),p.my-r/480.0f,2*r*desc.Height/(480.0f*desc.Width),2*r/480.0f,r==6?0xff000000:0xffffffff);
            dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
        }
    }
    state->Apply();
    state->Release();
}
