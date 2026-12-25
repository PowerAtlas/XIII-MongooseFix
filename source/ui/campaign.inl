// The PC save device stores its current .pro path in a narrow FString.
// Guard the offset against the supported WinDrv implementation before use.
static std::string NativeProfile()
{
    auto driver=GetModuleHandleW(L"WinDrv.dll");
    auto use=reinterpret_cast<const unsigned char*>(GetProcAddress(driver,
        "?OperationUseProfile@UPCSaveGameDevice@@AAEXXZ"));
    static constexpr unsigned char pathField[]={0x8d,0xbe,0x94,0x01,0,0};
    if (!use || std::memcmp(use+15,pathField,sizeof(pathField))) return {};
    auto slot=reinterpret_cast<void**>(GetProcAddress(GetModuleHandleW(L"Engine.dll"),
        "?Instance@USaveGameDevice@@1PAV1@A"));
    if (!slot || !*slot || !IsA(*slot,"PCSaveGameDevice")) return {};
    auto text=Read<const char*>(*slot,0x194);
    int size=Read<int>(*slot,0x198);
    if (!text || size<6 || size>MAX_PATH || size>Read<int>(*slot,0x19c) || text[size-1]) return {};
    std::string path(text,size-1);
    if (_stricmp(path.c_str()+size-5,".pro")) return {};
    path.resize(size-5);
    return path.substr(path.find_last_of("/\\")+1);
}

static std::string SelectedProfile(void* root)
{
    auto page=Field(root,"ActivePage");
    auto obj=page ? Read<void*>(page,0) : nullptr;
    // XIIIComboControl.Items is a TArray<FString> in display order.
    // CurrentProfile is committed only on confirmation.
    auto comboField=Field(obj,"ProfileCombo");
    auto combo=comboField ? Read<void*>(comboField,0) : nullptr;
    if (!IsA(combo,"XIIIComboControl")) return {};
    auto items=Field(combo,"Items");
    auto index=Field(combo,"Index");
    if (!items || !index) return {};
    struct StringItem { const char* text; int size, capacity; };
    auto list=Read<StringItem*>(items,0);
    const int count=Read<int>(items,4), pos=Read<int>(index,0);
    if (!list || count>1024 || count>Read<int>(items,8) || pos<0 || pos>=count) return {};
    const auto& item=list[pos];
    if (!item.text || item.size<2 || item.size>129 || item.size>item.capacity ||
        item.text[item.size-1]) return {};
    return std::string(item.text,item.size-1);
}

static void TrackCampaign(void* canvas, void* root, bool selecting)
{
    using FullName = const char*(__thiscall*)(void*,char*);
    static const auto full=reinterpret_cast<FullName>(GetProcAddress(GetModuleHandleW(L"Core.dll"),
        "?GetFullName@UObject@@QBEPBDPAD@Z"));
    static ULONGLONG next=0;
    static bool wasSelecting=false;
    static std::string lastMap;
    auto now=GetTickCount64();
    if (!full || (now<next && wasSelecting==selecting)) return;
    next=now+200;
    bool changed=selecting!=wasSelecting;
    wasSelecting=selecting;
    if (selecting)
    {
        auto name = SelectedProfile(root);
        if (name.empty()) return;
        static std::string prev;
        if (changed || prev!=name) { CampaignFrame("",name.c_str(),true,false); JProfileChanged(); }
        prev=name;
        jSelectedProfile=name;
        SelectCast("");
        lastMap.clear();
        return;
    }
    auto viewport=Read<void*>(canvas,nOffsetViewport);
    auto actorField=viewport ? Field(viewport,"Actor") : nullptr;
    auto actor=actorField ? Read<void*>(actorField,0) : nullptr;
    if (!actor) return;
    char buffer[1024]{};
    auto raw=full(actor,buffer);
    if (!raw) return;
    std::string path(raw);
    auto space=path.find(' '), dot=path.find('.');
    if (space==path.npos || dot==path.npos || dot<=space+1) return;
    auto map=path.substr(space+1,dot-space-1);
    for (char& c:map) if (c>='A' && c<='Z') c+='a'-'A';
    jSelectedProfile.clear();
    if (map==lastMap && !changed) return;
    SelectCast(map.c_str());
    lastMap=map;
    const auto step=CampaignFrame(map.c_str(),NativeProfile().c_str(),false,JourneyReplayActive());
    JourneyStep(step,map);
    JProfileChanged();
}
