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
int bannerImage = -1;
constexpr int wideBannerKey = PauseBanner - 4;
std::unordered_map<int,IDirect3DTexture9*> previews;
struct Preview { int index; GalleryPreviewArea area; };
std::vector<Preview> queued;
// Matches pageSize in source/ui/gallery.inl; tests/test_shared_constants.py guards it.
constexpr size_t previewQueueLimit = 6;

std::wstring Location(int id)
{
    auto key = std::string(Campaign::maps[id-6].art);
    return galleryRoot + L"../../../TexturesGenerated/HD/" + std::wstring(key.begin(),key.end()) + L".dds";
}

// The game binds four separate tiles. Split a managed location texture on
// BC block boundaries once on selection, with a centered 4:3 crop.
bool SplitLocation(IDirect3DDevice9* dev, int id)
{
    auto src = LoadDDS(dev, Location(id));
    if (!src) return false;
    D3DSURFACE_DESC d{};
    D3DLOCKED_RECT input{};
    bool ok = SUCCEEDED(src->GetLevelDesc(0,&d)) && d.Format==D3DFMT_DXT1 &&
        d.Width==2048 && d.Height==2048 && SUCCEEDED(src->LockRect(0,&input,nullptr,D3DLOCK_READONLY));
    if (ok)
    {
        for (int i=0;ok && i<4;++i)
        {
            D3DLOCKED_RECT out{};
            ok = SUCCEEDED(dev->CreateTexture(1024,768,1,0,d.Format,D3DPOOL_MANAGED,&profileImages[i],nullptr)) &&
                SUCCEEDED(profileImages[i]->LockRect(0,&out,nullptr,0));
            if (!ok) break;
            for (int y=0;y<192;++y)
                std::memcpy(static_cast<char*>(out.pBits)+out.Pitch*y,
                    static_cast<char*>(input.pBits)+input.Pitch*(64+192*(i/2)+y)+2048*(i%2),2048);
            ok = SUCCEEDED(profileImages[i]->UnlockRect(0));
        }
        src->UnlockRect(0);
    }
    src->Release();
    return ok;
}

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
    bannerImage = -1;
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
            // A complete set of purpose-built tiles takes priority over location art.
            const auto dir = galleryRoot + std::to_wstring(id) + L"/";
            for (int i=0; i<4; ++i)
            {
                profileImages[i] = LoadDDS(device, dir + std::to_wstring(i+1) + L".dds");
                if (!profileImages[i]) break;
            }
            auto discard = [] {
                for (auto& tex : profileImages)
                {
                    if (tex) tex->Release();
                    tex = nullptr;
                }
            };
            if (profileImages[3])
                Log("Profile: dedicated tiles %d",id);
            else
            {
                discard();
                if (id < 10 || !SplitLocation(device,id))
                {
                    discard();
                    Log("Profile: incomplete image %d, using original",id);
                }
            }
        }
        Log("Profile: selected %d", id);
    }
    return device->SetTexture(stage, profileImages[part] ? profileImages[part] : original);
}
}

#include "profile_progress.inl"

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
    if (galleryNames.size()==10)
        for (int level=4;level<Campaign::count;++level)
            galleryNames.emplace_back(Campaign::maps[level].title);
    StartGallery(system);
    Log("Profile: %d gallery entries", GalleryCount());
}

int GalleryCount() { return static_cast<int>(galleryNames.size()); }
const char *GalleryTitle(int i)
{
    return i >= 0 && i < GalleryCount() ? galleryNames[i].c_str() : "Original";
}


void GalleryPreview(int i, const GalleryPreviewArea &area)
{
    if (queued.size() < previewQueueLimit)
        queued.push_back({i, area});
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
    auto quad = [&](float x,float y,float w,float h,DWORD color,float top=0,float bottom=1,float left=0,float right=1)
    {
        x = x*desc.Width-0.5f; y = y*desc.Height-0.5f;
        w *= desc.Width; h *= desc.Height;
        const Vertex v[]={{x,y,0,1,color,left,top},{x+w,y,0,1,color,right,top},
            {x,y+h,0,1,color,left,bottom},{x+w,y+h,0,1,color,right,bottom}};
        dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,v,sizeof(Vertex));
    };
    for (auto& p : page)
    {
        const bool banner = p.index == PauseBanner;
        const int id = banner ? Campaign::image(liveChapter) : p.index;
        if (banner && !id) continue;
        const bool tiles = banner && id>=6 && id<=8;
        const int count = tiles || !id ? 4 : 1;
        if (banner && bannerImage != id)
        {
            for (int k=PauseBanner; k>=wideBannerKey; --k)
                if (auto old = previews.find(k); old != previews.end())
                {
                    if (old->second) old->second->Release();
                    previews.erase(old);
                }
            bannerImage = id;
            previews[wideBannerKey] = LoadDDS(dev,galleryRoot + std::to_wstring(id) + L"/pause.dds");
            Log("Gallery: pause banner %d",id);
            if (previews[wideBannerKey]) Log("Gallery: dedicated banner %d",id);
        }
        bool covered = false;
        // Cover the actual destination without stretching on ultrawide or 4:3.
        if (banner && previews[wideBannerKey])
        {
            auto tex = previews[wideBannerKey];
            D3DSURFACE_DESC src{};
            if (SUCCEEDED(tex->GetLevelDesc(0,&src)) && p.area.w>0 && p.area.h>0)
            {
                const float ratio = (p.area.w*desc.Width*src.Height)/(p.area.h*desc.Height*src.Width);
                const float u = 0.5f*(std::min)(1.0f,ratio);
                const float v = 0.5f*(std::min)(1.0f,1.0f/ratio);
                dev->SetTexture(0,tex);
                quad(p.area.x,p.area.y,p.area.w,p.area.h,0xffffffff,0.5f-v,0.5f+v,0.5f-u,0.5f+u);
                covered = true;
            }
        }
        for (int i=0; !covered && i<count; ++i)
        {
            const int key = banner ? PauseBanner-i : id ? id : -1-i;
            if (!previews.count(key))
            {
                wchar_t file[32];
                swprintf_s(file, L"%016llX.dds", static_cast<unsigned long long>(profileParts[i]));
                auto path = id ? galleryRoot + std::to_wstring(id) + L"/preview.dds" : galleryOriginal + file;
                if (!id) previews[key] = LoadDDS(dev,galleryRoot + L"../../../TexturesGenerated/HD/" + file,0,1024,[](size_t){return true;});
                if (id == DossierNormal || id == DossierHover)
                    path = galleryRoot + (id == DossierHover ? L"dossier-hover.dds" : L"dossier.dds");
                if (tiles)
                    path = galleryRoot + std::to_wstring(id) + L"/" + std::to_wstring(i+1) + L".dds";
                if (banner && id==3)
                    path = galleryRoot + L"pause.dds";
                if (id>=10)
                {
                    if (!banner) previews[key] = LoadDDS(dev,path);
                    if (!previews[key])
                        previews[key] = LoadDDS(dev,Location(id),0,banner ? 2048 : 1024,[](size_t){return true;});
                }
                else if (!previews[key])
                    previews[key] = LoadDDS(dev,path);
            }
            if (!previews[key]) continue;
            dev->SetTexture(0,previews[key]);
            if (p.index == PauseBanner)
            {
                const float span = (std::min)(1.0f, p.area.h*desc.Height*(id>=10 ? 1.0f : 4.0f/3.0f)/desc.Width);
                if (tiles)
                    quad(p.area.x+p.area.w*0.5f*(i%2),p.area.y+p.area.h*0.5f*(i/2),
                        p.area.w*0.5f,p.area.h*0.5f,0xffffffff,i<2 ? 1-span : 0,i<2 ? 1 : span);
                else quad(p.area.x,p.area.y,p.area.w,p.area.h,0xffffffff,0.5f-span*0.5f,0.5f+span*0.5f);
            }
            else if (id>=10)
            {
                D3DSURFACE_DESC src{};
                if (FAILED(previews[key]->GetLevelDesc(0,&src))) continue;
                // Non-square previews are already framed for the 160 by 116 card.
                const float inset = src.Width==src.Height ? 0.1375f : 0.0f;
                quad(p.area.x,p.area.y,p.area.w,p.area.h,0xffffffff,inset,1-inset);
            }
            else if (p.index) quad(p.area.x,p.area.y,p.area.w,p.area.h,0xffffffff);
            else quad(p.area.x+p.area.w*0.5f*(i%2),p.area.y+p.area.h*0.5f*(i/2),p.area.w*0.5f,p.area.h*0.5f,0xffffffff);
        }
        // The game cursor is drawn before EndScene. Keep its hotspot visible over a thumbnail.
        if (p.area.mouseX>=p.area.x && p.area.mouseX<p.area.x+p.area.w && p.area.mouseY>=p.area.y && p.area.mouseY<p.area.y+p.area.h)
        {
            dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
            for (int r : {6,4})
                quad(p.area.mouseX-r*desc.Height/(480.0f*desc.Width),p.area.mouseY-r/480.0f,2*r*desc.Height/(480.0f*desc.Width),2*r/480.0f,r==6?0xff000000:0xffffffff);
            dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
        }
    }
    state->Apply();
    state->Release();
}
