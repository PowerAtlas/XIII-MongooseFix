// SSH101a, called at the HUD boundary, outside UnrealScript expression evaluation.
// Look up actors afresh so travelling and loading saves cannot leave dangling pointers.
extern "C" int FourDue();
extern "C" void ThreeStation(int);
extern "C" bool FourBegin(int);
extern "C" bool FourInside();
extern "C" int FourEnd(int);
extern "C" void FourAway();
extern "C" bool FourLate(int);
static void FourCameras(void* hud,uint8_t* canvas,int& deferred,bool after=false) {
    if(!canvas || !hud || !shDrawPortalExec || bHudPass.load()) return;


    int slot=after?deferred:FourDue();
    if(slot<0)return;
    static unsigned seen=0;
    auto notice=[](unsigned bit,const char* msg){
        if(!(seen&bit)){seen|=bit; LogInfo("SSH1 CCTV: {}",msg);}
    };
    notice(1,"screen texture requested");
    static auto core=GetModuleHandleW(L"Core.dll");
    using Find=void*(__cdecl*)(void*,void*,const char*,int);
    static auto find=reinterpret_cast<Find>(GetProcAddress(core,"?StaticFindObject@UObject@@SAPAV1@PAVUClass@@PAV1@PBDH@Z"));
    static auto natives=reinterpret_cast<FARPROC*>(GetProcAddress(core,"?GNatives@@3PAP8UObject@@AEXAAUFFrame@@QAX@ZA"));
    if(!find || !natives){notice(2,"Core exports unavailable");return;}
    auto object=[](void* a,const char* k)->void*{
        auto f=a?static_cast<void**>(MongooseFindField(a,k)):nullptr;return f?*f:nullptr;
    };
    auto player=object(hud,"PawnOwner");
    if(!player)player=object(object(hud,"PlayerOwner"),"Pawn");
    auto level=object(hud,"Level");
    struct Vec {float x,y,z;};
    struct Rot {int pitch,yaw,roll;};
    auto loc=[](void* a){return a?static_cast<Vec*>(MongooseFindField(a,"Location")):nullptr;};
    auto xyz=loc(player);
    if(!level||!xyz||fabsf(xyz->x+8224)>1550||fabsf(xyz->y+416)>1550||fabsf(xyz->z+791)>540){
        FourAway();return;
    }
    // Nearest original CamViewTrigger, for manual portal reference captures.
    int station=-1;
    float best=110.f*110.f;
    for(int k=0;k<3;k++){
        constexpr float triggerX[]={-8322,-8106,-7928};
        float dx=xyz->x-triggerX[k],dy=xyz->y+282.f,dz=xyz->z+890.f;
        float dist=dx*dx+dy*dy+dz*dz;
        if(dist<best){best=dist;station=k;}
    }
    ThreeStation(station);
    static const char* names[]={"CameraDeSurveillance6","CameraDeSurveillance7","CameraDeSurveillance8"};
    static constexpr Vec points[]={{-8677,-3228,-786},{-4940,-3233,-779},{-5745,-2415,-783}};
    auto actor=find(nullptr,reinterpret_cast<void*>(-1),names[slot],0);
    if(!actor || _stricmp(MongooseObjectClassName(actor),"CameraDeSurveillance") || object(actor,"Level")!=level){
        notice(4,"waiting for level cameras");return;
    }
    auto pos=loc(actor);
    auto rot=static_cast<Rot*>(MongooseFindField(actor,"Rotation"));
    auto p=points[slot];
    if(!pos||!rot||fabsf(pos->x-p.x)>64||fabsf(pos->y-p.y)>64||fabsf(pos->z-p.z)>64){
        notice(8,"camera pose unavailable or different map");return;
    }
    // Constant expressions only. Resolve actual tokens from this build's dispatch table.
    static auto token=[](const char* name)->uint8_t{
        auto fn=GetProcAddress(core,name);
        if(fn)for(int i=1;i<256;++i)if(natives[i]==fn)return uint8_t(i);
        return 0;
    };
    static auto i=token("?execIntConst@UObject@@QAEXAAUFFrame@@QAX@Z");
    static auto o=token("?execObjectConst@UObject@@QAEXAAUFFrame@@QAX@Z");
    static auto v=token("?execVectorConst@UObject@@QAEXAAUFFrame@@QAX@Z");
    static auto r=token("?execRotationConst@UObject@@QAEXAAUFFrame@@QAX@Z");
    static auto t=token("?execTrue@UObject@@QAEXAAUFFrame@@QAX@Z");
    if(!i||!o||!v||!r||!t){notice(16,"unrecognized constant opcodes");return;}
    uint8_t args[80]={};unsigned n=0;
    auto emit=[&](uint8_t opcode,auto val){args[n++]=opcode;std::memcpy(args+n,&val,sizeof val);n+=sizeof val;};
    emit(i,0);emit(i,0);emit(i,768);emit(i,576);emit(o,actor);emit(v,*pos);emit(r,*rot);emit(i,75);
    args[n++]=t;args[n++]=0x16;
    struct Frame{void* vtable;void* node;void* context;uint8_t* code;void* pad[24];};
    static_assert(offsetof(Frame,code)==12);
    Frame stack{nullptr,nullptr,canvas,args,{}};
    if(!after && FourLate(slot)){deferred=slot;return;}
    if(!FourBegin(slot)){notice(32,"render target setup failed");return;}
    auto box=SaveBox(canvas);
    shDrawPortalExec.thiscall<void>(canvas,&stack,static_cast<void*>(nullptr));
    WriteBox(canvas,box);
    auto status=FourEnd(slot);
    if(status<0){notice(64,"capture missed, retaining last good frame; see CCTV H counters");return;}
    if(!(seen&(128u<<slot))){
        seen|=128u<<slot;
        LogInfo("SSH1 CCTV: {} queued for quadrant {} (768x576), candidates {}",names[slot],slot,status);
    }
}
