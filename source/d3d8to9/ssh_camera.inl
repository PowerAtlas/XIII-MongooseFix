// Three independent SSH101a views. Separate colour/depth so HUD and player depth survive.
namespace {
unsigned stats[135]{};
struct PortalFrame {
 IDirect3DDevice9* device{};
 IDirect3DTexture9* image{};
 IDirect3DSurface9 *scratch{},*depth{},*old{},*oldDepth{},*atlas{};
 IDirect3DSurface9 *frames[4]{},*tiny{},*cpu{},*back{};
 unsigned hash[4]{},unchanged[4]{};
 ULONGLONG updated[4]{};
 static constexpr int limit=6;
 IDirect3DSurface9* candidates[limit]{};
 int slot{},count{};
 bool late{},manualWorld{},cleanReady{};
 int cleanSlot=-1;
 ULONGLONG manualDue[2]{};
 IDirect3DSurface9* clean{};
 // Keep the first completed pass across repeated target switches on 6/7.
 int ring(int n)const{return slot==2?n%limit:n?1+(n-1)%(limit-1):0;}
 void captureManual(){
  if(!manualWorld)return;
  manualWorld=false;
  if(!valid||cleanReady||station<0||station>=2||!atlas||!manualView.Width)return;
  auto v=manualView;
  RECT r{LONG(v.X),LONG(v.Y),LONG(v.X+v.Width),LONG(v.Y+v.Height)};
  IDirect3DSurface9 *src=nullptr;D3DSURFACE_DESC desc{};
  if(SUCCEEDED(device->GetRenderTarget(0,&src))&&SUCCEEDED(src->GetDesc(&desc))&&
     r.right<=LONG(desc.Width)&&r.bottom<=LONG(desc.Height)&&
     (clean||SUCCEEDED(device->CreateRenderTarget(768,576,desc.Format,D3DMULTISAMPLE_NONE,0,FALSE,&clean,nullptr)))&&
     SUCCEEDED(device->StretchRect(src,&r,clean,nullptr,D3DTEXF_LINEAR))){
   cleanReady=true;cleanSlot=station;
  }else ++stats[111+station];
  drop(src);
 }
 void manualPublish(){
  if(!cleanReady)return;
  cleanReady=false;
  if(!valid||station!=cleanSlot||!atlas)return;
  int i=cleanSlot;manualDue[i]=GetTickCount64()+65;
  auto save=slot;slot=i;
  unsigned h=0,range=0;
  RECT dst{i*768,0,i*768+768,576};
  if(!inspect(clean,h,range))++stats[129+i];
  else if(FAILED(device->StretchRect(clean,nullptr,atlas,&dst,D3DTEXF_NONE)))++stats[111+i];
  else{
   auto prev=frames[i];frames[i]=clean;clean=prev;
   accept(h,range);++stats[126+i];
  }
  slot=save;
 }
 unsigned misses[4]{},retryNext{};
 double retryDue{};
 void miss(){
  if(misses[slot]<1000000)++misses[slot];
  ++stats[76+slot];
 }
 // A camera may be followed by a different 3D pass without changing target.
 void transform(D3DTRANSFORMSTATETYPE state,const D3DMATRIX* nextMatrix){
  if(!inside||!cameraDraw||!nextMatrix||(state!=D3DTS_PROJECTION && state!=D3DTS_VIEW))return;
  D3DMATRIX prev{};
  if(FAILED(device->GetTransform(state,&prev)))return;
  bool change=state==D3DTS_PROJECTION?
   (fabsf(prev._34-nextMatrix->_34)>.001f || fabsf(prev._11-nextMatrix->_11)>.01f ||
    fabsf(prev._22-nextMatrix->_22)>.01f):
   (fabsf(prev._41-nextMatrix->_41)+fabsf(prev._42-nextMatrix->_42)+fabsf(prev._43-nextMatrix->_43)>1.f);
  if(change){++stats[92+slot];seal();}
 }
 bool pending{},world{},failed{};
 // The engine can bind its saved back buffer again inside DrawPortal.
 // Redirect those binds even after the camera viewport has closed.
 bool redirect(IDirect3DDevice9* d,IDirect3DSurface9* target,IDirect3DSurface9* z){
  if(!inside||device!=d)return false;
  if(target==old||target==back||target==scratch){
   seal();
   ++stats[31];
   d->SetDepthStencilSurface(nullptr);
   if(FAILED(d->SetRenderTarget(0,scratch)) ||
      FAILED(d->SetDepthStencilSurface(z?depth:nullptr)))failed=true;
   return true;
  }
  seal();
  return false;
 }
 void seal(){
  if(!cameraDraw)return;
  RECT src{0,0,768,576};
  cameraDraw=false;
  // Retain the latest scene segments across engine rebinds, before HUD writes.
  auto dst=candidates[ring(count)];
  if(FAILED(device->StretchRect(scratch,&src,dst,nullptr,D3DTEXF_NONE)))failed=true;
  else {++count;++stats[60+slot];}
 }
 void before(IDirect3DDevice9* d){
  world=false;
  if(manual&&device==d&&!inside&&valid&&station>=0&&station<2&&!cleanReady&&
     manualView.Width&&GetTickCount64()>=manualDue[station]){
   D3DVIEWPORT9 v{};D3DMATRIX m{};DWORD fv=0;
   world=SUCCEEDED(d->GetViewport(&v))&&v.X==manualView.X&&v.Y==manualView.Y&&
    v.Width==manualView.Width&&v.Height==manualView.Height&&
    SUCCEEDED(d->GetFVF(&fv))&&(fv&D3DFVF_POSITION_MASK)!=D3DFVF_XYZRHW&&
    SUCCEEDED(d->GetTransform(D3DTS_PROJECTION,&m))&&fabsf(m._34)>.001f&&fabsf(m._44)<.001f;
   if(!world)captureManual();
   return;
  }
  if(!inside||device!=d)return;
  D3DVIEWPORT9 v{};
  IDirect3DSurface9* rt=nullptr;
  bool match=SUCCEEDED(d->GetRenderTarget(0,&rt))&&rt==scratch;
  drop(rt);
  if(!match||FAILED(d->GetViewport(&v))||v.X||v.Y||v.Width!=768||v.Height!=576){
   seal();return;
  }
  seen=true;
  D3DMATRIX m{};DWORD fv=0;
  d->GetFVF(&fv);
  world=SUCCEEDED(d->GetTransform(D3DTS_PROJECTION,&m)) &&
    fabsf(m._34)>0.001f && fabsf(m._44)<0.001f && (fv&D3DFVF_POSITION_MASK)!=D3DFVF_XYZRHW;
  if(!world){++stats[32];seal();}
 }
 // Inspect candidates outside BeginScene. Read back only 16x12 pixels.
 bool inspect(IDirect3DSurface9* candidate,unsigned& h,unsigned& range){
  D3DSURFACE_DESC desc{};
  D3DLOCKED_RECT lock{};
  if(FAILED(candidate->GetDesc(&desc)) ||
    (desc.Format!=D3DFMT_X8R8G8B8&&desc.Format!=D3DFMT_A8R8G8B8) ||
    (!tiny&&FAILED(device->CreateRenderTarget(16,12,desc.Format,D3DMULTISAMPLE_NONE,0,FALSE,&tiny,nullptr))) ||
    (!cpu&&FAILED(device->CreateOffscreenPlainSurface(16,12,desc.Format,D3DPOOL_SYSTEMMEM,&cpu,nullptr))) ||
    FAILED(device->StretchRect(candidate,nullptr,tiny,nullptr,D3DTEXF_LINEAR)) ||
    FAILED(device->GetRenderTargetData(tiny,cpu)) || FAILED(cpu->LockRect(&lock,nullptr,D3DLOCK_READONLY))){
   ++stats[33];return false;
  }
  h=2166136261u;unsigned lo=255,hi=0,flatRows=0,lowerBand=0;
  for(int y=0;y<12;y++){
   unsigned left=255,right=0;
   for(int x=0;x<16;x++){
   auto p=(unsigned char*)lock.pBits+y*lock.Pitch+x*4;
   auto l=(p[0]+2u*p[1]+p[2])/4;
   if(l<lo)lo=l;if(l>hi)hi=l;
   if(l<left)left=l;if(l>right)right=l;
   h=(h^(l>>2))*16777619u;
   }
   if(right-left<=1)++flatRows;
   if(y>=6 && right-left<=2 && right<48)++lowerBand;
  }
  cpu->UnlockRect();
  range=hi-lo;
  // Reject the repeated camera sample, solid clears and dark horizontal bands.
  // Darkness alone is not a rejection criterion.
  if(h==712187525u){++stats[72+slot];return false;}
  if(lowerBand>=5 || (hi<32 && range<=5)){++stats[88+slot];return false;}
  return range>1 && !(flatRows==12 && hi<48);
 }
 void accept(unsigned h,unsigned range){
   unchanged[slot]=hash[slot]==h?unchanged[slot]+1:0;
   hash[slot]=h;stats[48+slot]=range+1;
   auto now=GetTickCount64();
   if(updated[slot] && now-updated[slot]>stats[100+slot])stats[100+slot]=unsigned(now-updated[slot]);
   if(misses[slot]>=3)++stats[104+slot];
   misses[slot]=0;
   updated[slot]=now;
   mask|=1<<slot;valid=true;
 }
 void publish(){
  if(!pending)return;
  pending=false;
  auto c=stats+6*slot;
  LONG x=slot*768,y=0;
  RECT dst{x,y,x+768,y+576};
  for(int j=0;j<count && j<limit;j++){
   bool pinned=slot<2&&count>limit&&j==limit-1;
   auto& frame=candidates[pinned?0:ring(count-1-j)];
   unsigned h=0,range=0;
   if(!inspect(frame,h,range)){
    ++stats[64+slot];stats[80+slot]=h;continue;
   }
   if(FAILED(device->StretchRect(frame,nullptr,atlas,&dst,D3DTEXF_LINEAR))){++c[4];return;}
   auto previous=frames[slot];frames[slot]=frame;frame=previous;
   accept(h,range);
   if(pinned)++stats[132+slot];
   if(late)++stats[123+slot];
   if(j)++stats[68+slot];
   ++c[1];
   return;
  }
  miss(); // leave the previous quadrant and timestamp intact
 }
 D3DVIEWPORT9 vp{};
 bool inside{},seen{},requested{},manual{},valid{};
 int mask{},next{};
 bool initialized{},inView{},cameraDraw{},bound{};
 void draw(IDirect3DDevice9* d){
  if(device!=d)return;
  if(manual&&!inside){if(world)manualWorld=true;return;}
  if(inside){if(world){cameraDraw=true;++stats[36+slot];};return;}
  if(!bound||manual||!valid)return;
  IDirect3DBaseTexture9* tex=nullptr;
  if(SUCCEEDED(d->GetTexture(0,&tex))){
   if(tex==image){++stats[27];requested=true;}
   else bound=false;
   drop(tex);
  }
 }
 double due{};
 unsigned idle{};
 template<class T> static void drop(T*& p){if(p){p->Release();p=nullptr;}}
 void clear(){
  ++stats[30];
  for(auto& f:artwork)drop(f);drop(clean);
  for(auto& f:candidates)drop(f);for(auto& f:frames)drop(f);drop(tiny);drop(cpu);drop(back);drop(old);drop(oldDepth);drop(atlas);drop(depth);drop(scratch);drop(image);
  *this={};
 }
 // Five tiles: the three native views and the two original animation tracks.
 IDirect3DSurface9* artwork[4]{};
 int phase=-1,station=-1;
 D3DVIEWPORT9 manualView{};
 bool loadArt(D3DFORMAT format){
  HMODULE self{};
  if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
      reinterpret_cast<LPCWSTR>(&stats[0]),&self))return false;
  // The four BGRA frames ship with Complete, beside the plugin.
  wchar_t file[MAX_PATH]{};
  auto length=GetModuleFileNameW(self,file,MAX_PATH);
  if(!length||length>=MAX_PATH)return false;
  auto sep=wcsrchr(file,L'\\');
  if(!sep||length>MAX_PATH-24)return false;
  sep[1]=0;
  wcscat_s(file,L"SSH1-Barriers.bgra");
  constexpr DWORD pitch=768*4, size=pitch*576*4;
  HANDLE input=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
  if(input==INVALID_HANDLE_VALUE)return false;
  auto storage=std::unique_ptr<BYTE[]>(new(std::nothrow) BYTE[size]);
  DWORD count=0;
  bool loaded=storage&&GetFileSize(input,nullptr)==size&&
              ReadFile(input,storage.get(),size,&count,nullptr)&&count==size;
  CloseHandle(input);
  if(!loaded)return false;
  const BYTE* bytes=storage.get();
  for(int n=0;n<4;n++){
   if(artwork[n])continue;
   IDirect3DSurface9* surface=nullptr;
   if(FAILED(device->CreateOffscreenPlainSurface(768,576,format,D3DPOOL_SYSTEMMEM,&surface,nullptr)))return false;
   D3DLOCKED_RECT l{};
   if(FAILED(surface->LockRect(&l,nullptr,0))){drop(surface);return false;}
   for(int y=0;y<576;y++)memcpy((BYTE*)l.pBits+y*l.Pitch,bytes+(n*576+y)*pitch,pitch);
   surface->UnlockRect();artwork[n]=surface;
  }
  return true;
 }
 bool animate(int frame){
  if(!atlas||!artwork[3])return false;
  if(frame==phase)return true;
  for(int k=0;k<5;k++){
   if(k<3&&(mask&(1<<k)))continue;
   POINT at{(k%3)*768,(k/3)*576};
   if(FAILED(device->UpdateSurface(artwork[frame*2+(k==4||k==1)],nullptr,atlas,&at)))return false;
  }
  phase=frame;return true;
 }
 void manualEnd(){ captureManual();manual=false; }
 // Isolate only confirmed monitor draws. Preserve all unrelated material state.
 struct Display {
  IDirect3DDevice9* d{};
  DWORD op{},arg{},next{},test{},blend{},fog{};
  Display(PortalFrame& p,IDirect3DDevice9* dev){
   if(p.inside||p.manual||!p.valid||!p.bound||p.device!=dev)return;
   IDirect3DBaseTexture9* t=nullptr;
   if(FAILED(dev->GetTexture(0,&t)))return;
   bool matched=t==p.image;drop(t);
   if(!matched)return;
   IDirect3DPixelShader9* shader=nullptr;
   if(FAILED(dev->GetPixelShader(&shader)))return;
   if(shader){drop(shader);++stats[87];return;}
   if(FAILED(dev->GetTextureStageState(0,D3DTSS_COLOROP,&op))||
      FAILED(dev->GetTextureStageState(0,D3DTSS_COLORARG1,&arg))||
      FAILED(dev->GetTextureStageState(1,D3DTSS_COLOROP,&next))||
      FAILED(dev->GetRenderState(D3DRS_ALPHATESTENABLE,&test))||
      FAILED(dev->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend))||
      FAILED(dev->GetRenderState(D3DRS_FOGENABLE,&fog)))return;
   d=dev;
   d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
   d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
   d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
   d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
   d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
   d->SetRenderState(D3DRS_FOGENABLE,FALSE);
   ++stats[86];
  }
  ~Display(){
   if(!d)return;
   d->SetTextureStageState(0,D3DTSS_COLORARG1,arg);
   d->SetTextureStageState(0,D3DTSS_COLOROP,op);
   d->SetTextureStageState(1,D3DTSS_COLOROP,next);
   d->SetRenderState(D3DRS_ALPHATESTENABLE,test);
   d->SetRenderState(D3DRS_ALPHABLENDENABLE,blend);
   d->SetRenderState(D3DRS_FOGENABLE,fog);
  }
 };
 void present(){
  publish();manualPublish();
  if(initialized&&phase>=0&&!animate(int((GetTickCount64()/650)%2)))++stats[85];
  if(requested||valid)idle=0;
  else if(++idle>600 && image){clear();return;}
  requested=false;
 }
 void viewport(IDirect3DDevice9* dev,const D3DVIEWPORT9& v){
  if(manual&&manualWorld&&device==dev&&(manualView.X!=v.X||manualView.Y!=v.Y||manualView.Width!=v.Width||manualView.Height!=v.Height))captureManual();
  if(manual&&device==dev&&v.Width>=160&&v.Height>=120&&fabsf(3.f*v.Width-4.f*v.Height)<=6.f && (v.X||v.Y))
   manualView=v;
  if(inside && device==dev){
   inView=v.X==0 && v.Y==0 && v.Width==768 && v.Height==576;
   if(!inView)seal();
   seen|=inView;
  }
 }
 void restore(){
  auto d=device;
  if(inside){
   d->SetDepthStencilSurface(nullptr);
   auto hr=d->SetRenderTarget(0,old);
   auto dz=d->SetDepthStencilSurface(oldDepth);
   auto view=d->SetViewport(&vp);
   if(FAILED(hr)||FAILED(dz)||FAILED(view)){failed=true;++stats[34];}
  }
  drop(back);drop(oldDepth);drop(old);inside=false;
 }
 bool begin(int index){
  auto d=device;
  if(!d||inside||manual||pending||index<0||index>=3)return false;
  slot=index;count=0;world=failed=false;
  D3DSURFACE_DESC rt{},ds{};
  if(FAILED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back)) || FAILED(d->GetRenderTarget(0,&old)) || FAILED(d->GetDepthStencilSurface(&oldDepth)) ||
     FAILED(old->GetDesc(&rt)) || FAILED(oldDepth->GetDesc(&ds)) || FAILED(d->GetViewport(&vp)) ||
     rt.Width<768 || rt.Height<576 ||
     (!image && FAILED(d->CreateTexture(2304,1152,1,D3DUSAGE_RENDERTARGET,rt.Format,D3DPOOL_DEFAULT,&image,nullptr))) ||
     (!atlas && FAILED(image->GetSurfaceLevel(0,&atlas))) ||
     (!frames[slot] && FAILED(d->CreateRenderTarget(768,576,rt.Format,D3DMULTISAMPLE_NONE,0,FALSE,&frames[slot],nullptr))) ||
     (!scratch && FAILED(d->CreateRenderTarget(rt.Width,rt.Height,rt.Format,D3DMULTISAMPLE_NONE,0,FALSE,&scratch,nullptr))) ||
     (!depth && FAILED(d->CreateDepthStencilSurface(rt.Width,rt.Height,ds.Format,D3DMULTISAMPLE_NONE,0,TRUE,&depth,nullptr))) ||
     (!initialized && FAILED(d->ColorFill(atlas,nullptr,0xff080e19)))){
   restore();return false;
  }
  for(auto& frame:candidates){
   if(!frame && FAILED(d->CreateRenderTarget(768,576,rt.Format,D3DMULTISAMPLE_NONE,0,FALSE,&frame,nullptr))){
    restore();return false;
   }
  }
  D3DRECT region{0,0,768,576};
  if(!initialized && (!loadArt(rt.Format)||!animate(0))){restore();return false;}
  initialized=valid=true;inside=true;seen=inView=cameraDraw=false;
  if(FAILED(d->SetDepthStencilSurface(nullptr)) || FAILED(d->SetRenderTarget(0,scratch)) ||
     FAILED(d->SetDepthStencilSurface(depth)) ||
     FAILED(d->Clear(1,&region,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff080e19,1,0))){restore();return false;}
  return true;
 }
 int finish(int index){
  seal();
  restore();
  auto c=stats+6*slot;
  if(!seen){++c[2];return -1;}
  if(failed||index!=slot){++c[3];return -2;}
  if(!count){++c[5];return -4;}
  pending=true;
  return count;
 }
} portal;
}
extern "C" void SshPortalBegin(){++stats[28];portal.manualWorld=false;portal.manualView={};portal.manual=true;}
extern "C" void SshPortalEnd(){portal.manualEnd();}
extern "C" void ThreeStation(int i){portal.station=i;}
extern "C" void FourAway(){portal.station=-1;portal.cleanReady=portal.manualWorld=false;++stats[29];portal.valid=false;portal.pending=false;}
extern "C" bool FourLate(int i){
 // Alternate pre/post HUD after two misses, without increasing the render budget.
 portal.late=i>=0&&i<2&&portal.misses[i]>=2&&(portal.misses[i]%2==0);
 if(portal.late)++stats[120+i];
 return portal.late;
}
extern "C" int FourDue(){
 if((!portal.requested && !portal.valid)||portal.inside||portal.pending||portal.manual)return -1;
 LARGE_INTEGER f{},q{};QueryPerformanceFrequency(&f);QueryPerformanceCounter(&q);
 double now=double(q.QuadPart)/double(f.QuadPart);
 // At most eight extra attempts/s, between normal updates. Keep round robin intact.
 if(now<portal.due){
  if(now>=portal.retryDue && portal.due-now>.004 && portal.due-now<.013){
   for(unsigned k=0;k<3;k++){
    unsigned i=(portal.retryNext+k)%3;
    if(portal.misses[i]<3)continue;
    portal.retryNext=(i+1)%3;portal.retryDue=now+.125;
    ++stats[96+i];++stats[6*i];return int(i);
   }
  }
  return -1;
 }
 portal.due=(now-portal.due>0.023?now:portal.due)+1.0/45;
 int slot=portal.next;portal.next=(slot+1)%3;++stats[6*slot];return slot;
}
extern "C" unsigned FourRecovery(int i){return i>=0&&i<3?portal.misses[i]:0;}
extern "C" bool FourBegin(int i){return portal.begin(i);}
extern "C" bool FourInside(){return portal.inside;}
extern "C" int FourEnd(int slot){return portal.finish(slot);}
