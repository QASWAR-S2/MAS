#include "media.h"
#include <roapi.h>
#include <winstring.h>
#include <asyncinfo.h>
#include <shcore.h>
#include <wincodec.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <propsys.h>
#include <winioctl.h>
#include <netlistmgr.h>
struct IMeter:IUnknown{virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float*)=0;};static const GUID I_Meter={0xC02216F6,0x8C67,0x4B5B,{0x9D,0x00,0xD0,0x08,0xE7,0x3E,0x00,0x64}};
struct Lock{static CRITICAL_SECTION*cs(){static CRITICAL_SECTION c;static bool i=(InitializeCriticalSection(&c),true);(void)i;return &c;}Lock(){EnterCriticalSection(cs());}~Lock(){LeaveCriticalSection(cs());}};
Media g_media;static HWND wnd;static HANDLE th;static volatile bool quit;static volatile int cmd=-1;static volatile double cmdV;static HANDLE wake;
#define M(n) virtual HRESULT STDMETHODCALLTYPE n()=0;
struct IProps:IInspectable{virtual HRESULT STDMETHODCALLTYPE Title(HSTRING*)=0;M(Sub)M(AA)virtual HRESULT STDMETHODCALLTYPE Artist(HSTRING*)=0;M(Al)M(Tn)M(Ge)M(Ac)M(Pt)virtual HRESULT STDMETHODCALLTYPE Thumbnail(IUnknown**)=0;};
struct IPlay:IInspectable{M(Ctl)virtual HRESULT STDMETHODCALLTYPE Status(int*)=0;};
struct ITime:IInspectable{virtual HRESULT STDMETHODCALLTYPE Start(INT64*)=0;virtual HRESULT STDMETHODCALLTYPE End(INT64*)=0;M(Mn)M(Mx)virtual HRESULT STDMETHODCALLTYPE Pos(INT64*)=0;virtual HRESULT STDMETHODCALLTYPE Upd(INT64*)=0;};
struct ISess:IInspectable{M(App)virtual HRESULT STDMETHODCALLTYPE PropsAsync(IUnknown**)=0;virtual HRESULT STDMETHODCALLTYPE Timeline(ITime**)=0;virtual HRESULT STDMETHODCALLTYPE Info(IPlay**)=0;M(Pl)M(Pa)M(St)M(Re)M(Ff)M(Rw)virtual HRESULT STDMETHODCALLTYPE Next(IUnknown**)=0;virtual HRESULT STDMETHODCALLTYPE Prev(IUnknown**)=0;M(Cu)M(Cd)virtual HRESULT STDMETHODCALLTYPE Toggle(IUnknown**)=0;M(Rp)M(Rt)M(Sh)virtual HRESULT STDMETHODCALLTYPE Seek(INT64,IUnknown**)=0;};
struct IMgr:IInspectable{virtual HRESULT STDMETHODCALLTYPE Current(ISess**)=0;};
struct IMgrS:IInspectable{virtual HRESULT STDMETHODCALLTYPE Request(IUnknown**)=0;};
struct IRef:IInspectable{virtual HRESULT STDMETHODCALLTYPE Open(IUnknown**)=0;};
struct IOp:IInspectable{M(pc)M(gc)virtual HRESULT STDMETHODCALLTYPE GetResults(void**)=0;};
#undef M
static const GUID I_MgrS={0x2050c4ee,0x11a0,0x57de,{0xae,0xd7,0xc9,0x7c,0x70,0x33,0x82,0x45}};
template<class T>static void rel(T*&p){if(p){p->Release();p=0;}}
static void*wait(IUnknown*op,int ms=1500){if(!op)return 0;void*r=0;IAsyncInfo*i=0;if(SUCCEEDED(op->QueryInterface(__uuidof(IAsyncInfo),(void**)&i))){AsyncStatus s=Started;for(int k=0;k<ms/5;k++){i->get_Status(&s);if(s!=Started)break;Sleep(5);}if(s==Completed)((IOp*)op)->GetResults(&r);else i->Cancel();i->Release();}op->Release();return r;}
static wstring hs(HSTRING h){UINT32 n=0;const wchar_t*p=WindowsGetStringRawBuffer(h,&n);wstring s(p?p:L"",n);WindowsDeleteString(h);return s;}
bool thumb(IUnknown*ref,Media&m){
 IUnknown*op=0;if(FAILED(((IRef*)ref)->Open(&op)))return false;IUnknown*st=(IUnknown*)wait(op);if(!st)return false;IStream*is=0;typedef HRESULT(WINAPI*F)(IUnknown*,REFIID,void**);static F f=(F)(void*)GetProcAddress(LoadLibraryW(L"shcore.dll"),"CreateStreamOverRandomAccessStream");HRESULT hr=f?f(st,__uuidof(IStream),(void**)&is):E_FAIL;st->Release();if(FAILED(hr))return false;
 IWICImagingFactory*w=0;IWICBitmapDecoder*d=0;IWICBitmapFrameDecode*fr=0;IWICFormatConverter*c=0;IWICBitmapScaler*sc=0;IWICBitmapClipper*cl=0;bool ok=false;
 if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,0,CLSCTX_INPROC_SERVER,__uuidof(IWICImagingFactory),(void**)&w))&&SUCCEEDED(w->CreateDecoderFromStream(is,0,WICDecodeMetadataCacheOnDemand,&d))&&SUCCEEDED(d->GetFrame(0,&fr))){UINT a,b;fr->GetSize(&a,&b);UINT q=min(a,b);WICRect r{(INT)(a-q)/2,(INT)(b-q)/2,(INT)q,(INT)q};
  w->CreateBitmapClipper(&cl);w->CreateBitmapScaler(&sc);w->CreateFormatConverter(&c);if(q&&SUCCEEDED(cl->Initialize(fr,&r))&&SUCCEEDED(sc->Initialize(cl,128,128,WICBitmapInterpolationModeFant))&&SUCCEEDED(c->Initialize(sc,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))){m.art.resize(128*128);ok=SUCCEEDED(c->CopyPixels(0,512,128*512,(BYTE*)m.art.data()));}}
 rel(c);rel(sc);rel(cl);rel(fr);rel(d);rel(w);is->Release();if(!ok)m.art.clear();
 else{double R=0,G=0,Bl=0,wt=0;for(size_t i=0;i<m.art.size();i+=7){int r=m.art[i]>>16&255,g=m.art[i]>>8&255,b=m.art[i]&255,mx=max(r,max(g,b)),mn=min(r,min(g,b));double k=pow((mx-mn)/255.,1.5)*mx+.4;R+=r*k;G+=g*k;Bl+=b*k;wt+=k;}R/=wt;G/=wt;Bl/=wt;double q=235/max(1.,max(R,max(G,Bl)));auto z=[&](double v){return(DWORD)std::clamp(v*q*.88+28,0.,255.);};m.tint=z(R)<<16|z(G)<<8|z(Bl);}
 return ok;}
// a picture file as a 128x128 square, cropped from the middle
bool thumbFile(const wstring&path,vector<DWORD>&out){IWICImagingFactory*w=0;IWICBitmapDecoder*d=0;IWICBitmapFrameDecode*fr=0;IWICFormatConverter*c=0;IWICBitmapScaler*sc=0;IWICBitmapClipper*cl=0;bool ok=false;
 if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,0,CLSCTX_INPROC_SERVER,__uuidof(IWICImagingFactory),(void**)&w))&&SUCCEEDED(w->CreateDecoderFromFilename(path.c_str(),0,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d))&&SUCCEEDED(d->GetFrame(0,&fr))){UINT a=0,b=0;fr->GetSize(&a,&b);UINT q=min(a,b);WICRect r{(INT)(a-q)/2,(INT)(b-q)/2,(INT)q,(INT)q};w->CreateBitmapClipper(&cl);w->CreateBitmapScaler(&sc);w->CreateFormatConverter(&c);
  if(q&&SUCCEEDED(cl->Initialize(fr,&r))&&SUCCEEDED(sc->Initialize(cl,128,128,WICBitmapInterpolationModeFant))&&SUCCEEDED(c->Initialize(sc,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))){out.resize(128*128);ok=SUCCEEDED(c->CopyPixels(0,512,128*512,(BYTE*)out.data()));}}
 rel(c);rel(sc);rel(cl);rel(fr);rel(d);rel(w);if(!ok)out.clear();return ok;}
bool savePng(HBITMAP h,const wstring&path){IWICImagingFactory*w=0;IWICBitmap*b=0;IWICStream*st=0;IWICBitmapEncoder*e=0;IWICBitmapFrameEncode*f=0;IPropertyBag2*pb=0;bool ok=false;
 if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,0,CLSCTX_INPROC_SERVER,__uuidof(IWICImagingFactory),(void**)&w))&&SUCCEEDED(w->CreateBitmapFromHBITMAP(h,0,WICBitmapIgnoreAlpha,&b))&&SUCCEEDED(w->CreateStream(&st))&&SUCCEEDED(st->InitializeFromFilename(path.c_str(),GENERIC_WRITE))&&SUCCEEDED(w->CreateEncoder(GUID_ContainerFormatPng,0,&e))&&SUCCEEDED(e->Initialize(st,WICBitmapEncoderNoCache))&&SUCCEEDED(e->CreateNewFrame(&f,&pb))&&SUCCEEDED(f->Initialize(pb)))ok=SUCCEEDED(f->WriteSource(b,0))&&SUCCEEDED(f->Commit())&&SUCCEEDED(e->Commit());
 rel(pb);rel(f);rel(e);rel(st);rel(b);rel(w);return ok;}
// ---- audio endpoint
static IMMDeviceEnumerator*en;static IAudioEndpointVolume*ev;static IMeter*mt;static wstring devId;
struct VC:IAudioEndpointVolumeCallback{HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r,void**p)override{if(r==__uuidof(IUnknown)||r==__uuidof(IAudioEndpointVolumeCallback)){*p=this;return S_OK;}*p=0;return E_NOINTERFACE;}ULONG STDMETHODCALLTYPE AddRef()override{return 2;}ULONG STDMETHODCALLTYPE Release()override{return 1;}HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA d)override{PostMessageW(wnd,WM_VOL,(WPARAM)lround(d->fMasterVolume*100),d->bMuted);return S_OK;}};static VC vc;
static bool audio(){if(!en&&FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),0,CLSCTX_ALL,__uuidof(IMMDeviceEnumerator),(void**)&en)))return false;return true;}
static void audioDev(bool*phones,wstring*name){ // picks up a changed default output
 if(!audio())return;IMMDevice*d=0;if(FAILED(en->GetDefaultAudioEndpoint(eRender,eConsole,&d))||!d)return;LPWSTR id=0;d->GetId(&id);wstring s=id?id:L"";CoTaskMemFree(id);
 if(s!=devId){bool first=devId.empty();devId=s;Lock lk;if(ev){ev->UnregisterControlChangeNotify(&vc);rel(ev);}rel(mt);d->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,0,(void**)&ev);d->Activate(I_Meter,CLSCTX_ALL,0,(void**)&mt);if(ev)ev->RegisterControlChangeNotify(&vc);
  if(!first){IPropertyStore*ps=0;if(SUCCEEDED(d->OpenPropertyStore(STGM_READ,&ps))){PROPVARIANT v;PropVariantInit(&v);static const PROPERTYKEY FF={{0x1da5d803,0xd492,0x4edd,{0x8c,0x23,0xe0,0xc0,0xff,0xee,0x7f,0x0e}},0},NM={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};if(SUCCEEDED(ps->GetValue(FF,&v))&&v.vt==VT_UI4)*phones=v.ulVal==3||v.ulVal==5;PropVariantClear(&v);if(SUCCEEDED(ps->GetValue(NM,&v))&&v.vt==VT_LPWSTR)*name=v.pwszVal;PropVariantClear(&v);ps->Release();}}}
 d->Release();}
float volGet(){Lock lk;float f=0;if(ev)ev->GetMasterVolumeLevelScalar(&f);return f;}void volSet(float v){Lock lk;if(ev)ev->SetMasterVolumeLevelScalar(std::clamp(v,0.f,1.f),0);}bool volMuted(){Lock lk;BOOL b=0;if(ev)ev->GetMute(&b);return b;}void volMute(bool b){Lock lk;if(ev)ev->SetMute(b,0);}float volPeak(){Lock lk;float f=0;if(mt)mt->GetPeakValue(&f);return f;}
// ---- laptop panel brightness
#define IOQ CTL_CODE(FILE_DEVICE_VIDEO,294,METHOD_BUFFERED,FILE_ANY_ACCESS)
static HANDLE lcd(){return CreateFileW(L"\\\\.\\LCD",GENERIC_READ|GENERIC_WRITE,3,0,OPEN_EXISTING,0,0);}
int brightGet(){HANDLE h=lcd();if(h==INVALID_HANDLE_VALUE)return -1;BYTE b[3]={};DWORD n;BOOL ok=DeviceIoControl(h,CTL_CODE(FILE_DEVICE_VIDEO,294,METHOD_BUFFERED,FILE_ANY_ACCESS),0,0,b,3,&n,0);CloseHandle(h);return ok?b[1]:-1;}
void brightSet(int v){HANDLE h=lcd();if(h==INVALID_HANDLE_VALUE)return;BYTE b[3]={3,(BYTE)std::clamp(v,0,100),(BYTE)std::clamp(v,0,100)};DWORD n;DeviceIoControl(h,CTL_CODE(FILE_DEVICE_VIDEO,295,METHOD_BUFFERED,FILE_ANY_ACCESS),b,3,0,0,&n,0);CloseHandle(h);}
// ---- network: cheap state query each cycle, the name only when something changed
struct NetS{int kind=-1;wstring name;}; // 0 offline 1 cable 2 wifi 3 other
static const GUID C_NLM={0xDCB00C01,0x570F,0x4A9B,{0x8D,0x69,0x19,0x9F,0xDB,0xA5,0x72,0x3B}};
static NetS netNow(bool full){static HMODULE ip=LoadLibraryW(L"iphlpapi.dll");struct Hint{int level,cost;BYTE b[4];};typedef DWORD(WINAPI*GH)(Hint*);static GH gh=ip?(GH)(void*)GetProcAddress(ip,"GetNetworkConnectivityHint"):0;NetS r;static INetworkListManager*nl;if(!nl)CoCreateInstance(C_NLM,0,CLSCTX_ALL,__uuidof(INetworkListManager),(void**)&nl);
 int on=-1;Hint q{};if(gh&&!gh(&q)&&q.level>0&&q.level<5)on=q.level==3;if(on<0&&nl){VARIANT_BOOL b=0;if(SUCCEEDED(nl->IsConnectedToInternet(&b)))on=b!=0;}if(on<0)return r;r.kind=on?3:0;if(!on)return r;if(!full){r.kind=9;return r;}
 typedef DWORD(WINAPI*BI)(ULONG,PDWORD);typedef DWORD(WINAPI*IE)(BYTE*);BI bi=(BI)(void*)GetProcAddress(ip,"GetBestInterface");IE ie=(IE)(void*)GetProcAddress(ip,"GetIfEntry");DWORD ix=0;if(bi&&ie&&!bi(0x01010101,&ix)){vector<BYTE> row(860);*(DWORD*)(row.data()+512)=ix;if(!ie(row.data())){DWORD ty=*(DWORD*)(row.data()+516);r.kind=ty==71?2:ty==6?1:3;}} // MIB_IFROW: name[256], index, type
 if(nl){IEnumNetworks*e=0;if(SUCCEEDED(nl->GetNetworks(NLM_ENUM_NETWORK_CONNECTED,&e))&&e){INetwork*w=0;ULONG g=0;while(e->Next(1,&w,&g)==S_OK&&g){VARIANT_BOOL b=0;w->get_IsConnectedToInternet(&b);BSTR n=0;if((b||r.name.empty())&&SUCCEEDED(w->GetName(&n))&&n){r.name=n;SysFreeString(n);}w->Release();if(b)break;}e->Release();}}return r;}
// ---- microphone in use (same registry Windows uses for its own indicator)
static bool micScan(HKEY root,const wchar_t*path,wstring&who){HKEY k;if(RegOpenKeyExW(root,path,0,KEY_READ,&k))return false;bool r=false;wchar_t n[512];for(DWORD i=0;!r;i++){DWORD c=512;if(RegEnumKeyExW(k,i,n,&c,0,0,0,0))break;if(!wcscmp(n,L"NonPackaged")){r=micScan(k,n,who);continue;}ULONGLONG a=0,b=0;DWORD z=8;RegGetValueW(k,n,L"LastUsedTimeStart",RRF_RT_QWORD,0,&a,&z);z=8;if(!RegGetValueW(k,n,L"LastUsedTimeStop",RRF_RT_QWORD,0,&b,&z)&&a&&!b){who=n;size_t p=who.find_last_of(L'#');if(p!=wstring::npos)who=who.substr(p+1);p=who.find(L'_');if(p!=wstring::npos)who=who.substr(0,p);p=who.rfind(L".exe");if(p!=wstring::npos)who=who.substr(0,p);p=who.find_last_of(L'.');if(p!=wstring::npos)who=who.substr(p+1);r=true;}}RegCloseKey(k);return r;}
static void post(int k,const wstring&t=L"",double v=0,double r=0){PostMessageW(wnd,WM_SYS,0,(LPARAM)new SysEv{k,t,v,r});}
// ---- downloads: a partial file counts only while it is really growing, so old leftovers never show up
struct DlState{wstring path,name;double mb=0,rate=0;};
static ULONGLONG now64(){FILETIME t;GetSystemTimeAsFileTime(&t);return(ULONGLONG)t.dwHighDateTime<<32|t.dwLowDateTime;}
static bool partial(const wstring&n){for(auto x:{L".crdownload",L".part",L".opdownload",L".download"}){size_t l=wcslen(x);if(n.size()>l&&!_wcsicmp(n.c_str()+n.size()-l,x))return true;}return false;}
static wstring nice(wstring n){n=n.substr(0,n.rfind(L'.'));if(n.find(L"Unconfirmed ")==0||n.find(L"غير مؤكد")==0)return L"";size_t e=n.rfind(L'.');if(e!=wstring::npos&&e>9){size_t b=n.rfind(L'.',e-1);if(b!=wstring::npos&&e-b==9){bool al=true;for(size_t i=b+1;i<e;i++)al&=iswalnum(n[i])!=0;if(al)n.erase(b,9);}}return n;} // Firefox adds a random part
static DlState downloads(const wstring&dir){struct F{wstring n;ULONGLONG z,at;double rate;bool seen;};static vector<F> v;static bool first=true;static ULONGLONG lastT=0;ULONGLONG t=GetTickCount64();DlState r;double best=-1;for(auto&f:v)f.seen=false;WIN32_FIND_DATAW w;HANDLE h=FindFirstFileW((dir+L"\\*").c_str(),&w);if(h==INVALID_HANDLE_VALUE)return r;double dt=lastT?max(.2,(t-lastT)/1000.):1;lastT=t;
 do{if(w.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY||!partial(w.cFileName))continue;ULONGLONG z=(ULONGLONG)w.nFileSizeHigh<<32|w.nFileSizeLow;HANDLE q=CreateFileW((dir+L"\\"+w.cFileName).c_str(),0,7,0,OPEN_EXISTING,0,0);LARGE_INTEGER li;if(q!=INVALID_HANDLE_VALUE){if(GetFileSizeEx(q,&li))z=li.QuadPart;CloseHandle(q);}
  F*f=0;for(auto&x:v)if(x.n==w.cFileName)f=&x;if(!f){v.push_back({w.cFileName,z,first?0:t,0,true});f=&v.back();if(first)continue;}else if(z>f->z){double k=(z-f->z)/dt;f->rate=f->rate>0?f->rate*.65+k*.35:k;f->z=z;f->at=t;}else{f->z=z;f->rate*=.6;}f->seen=true;
  if(f->at&&t-f->at<6500&&f->rate+1>best){best=f->rate+1;r={dir+L"\\"+f->n,nice(f->n),z/1048576.,f->rate/1048576.};}
 }while(FindNextFileW(h,&w));FindClose(h);first=false;std::erase_if(v,[](const F&f){return !f.seen;});return r;}
static wstring newest(const wstring&dir){WIN32_FIND_DATAW f;ULONGLONG best=0,n=now64();wstring bn;HANDLE h=FindFirstFileW((dir+L"\\*").c_str(),&f);if(h==INVALID_HANDLE_VALUE)return L"";do{if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY||partial(f.cFileName)||(!f.nFileSizeLow&&!f.nFileSizeHigh))continue;ULONGLONG b=(ULONGLONG)f.ftLastWriteTime.dwHighDateTime<<32|f.ftLastWriteTime.dwLowDateTime,c=(ULONGLONG)f.ftCreationTime.dwHighDateTime<<32|f.ftCreationTime.dwLowDateTime;b=max(b,c);if(b>best){best=b;bn=f.cFileName;}}while(FindNextFileW(h,&f));FindClose(h);return best+300000000ULL>n&&bn.size()?dir+L"\\"+bn:L"";} // finished within the last 30 s, otherwise it was cancelled
static bool readMedia(ISess*s,Media&m,wstring&key){
 IPlay*pi=0;int st=0;if(SUCCEEDED(s->Info(&pi))&&pi){pi->Status(&st);pi->Release();}m.playing=st==4;ITime*tl=0;if(SUCCEEDED(s->Timeline(&tl))&&tl){INT64 a=0,b=0,c=0,u=0;tl->Start(&a);tl->End(&b);tl->Pos(&c);tl->Upd(&u);m.dur=(b-a)/1e7;m.pos=(c-a)/1e7;if(m.playing&&u>0){FILETIME f;GetSystemTimeAsFileTime(&f);double d=(((INT64)f.dwHighDateTime<<32|f.dwLowDateTime)-u)/1e7;if(d>0&&d<36000)m.pos+=d;}if(m.dur>0)m.pos=min(m.pos,m.dur);tl->Release();}m.at=GetTickCount64();
 IUnknown*op=0;if(FAILED(s->PropsAsync(&op)))return false;IProps*p=(IProps*)wait(op);if(!p)return false;HSTRING h=0;p->Title(&h);m.title=hs(h);h=0;p->Artist(&h);m.artist=hs(h);m.have=!m.title.empty();wstring k=m.title+L"|"+m.artist;
 // players announce a new title first and its picture seconds later, sometimes still handing out the old one: keep asking for a while, then now and then
 static ULONGLONG t0=0,next=0;ULONGLONG n=GetTickCount64();if(k!=key){key=k;t0=n;next=0;m.art.clear();m.sum=0;}
 if(m.have&&n>=next){next=n+(n-t0<12000?900:n-t0<40000?4000:20000);IUnknown*r=0;if(SUCCEEDED(p->Thumbnail(&r))&&r){Media q;if(thumb(r,q)){size_t h=q.art.size();for(size_t i=0;i<q.art.size();i+=5)h=h*1000003u+q.art[i];if(h!=m.sum){m.art=std::move(q.art);m.tint=q.tint;m.sum=h;}}r->Release();}}p->Release();return true;}
static DWORD WINAPI run(void*){
 CoInitializeEx(0,COINIT_MULTITHREADED);IMgr*mgr=0;typedef HRESULT(WINAPI*GF)(HSTRING,REFIID,void**);HMODULE cb=LoadLibraryW(L"combase.dll");GF gf=(GF)(void*)GetProcAddress(cb,"RoGetActivationFactory");typedef HRESULT(WINAPI*RI)(int);RI ri=(RI)(void*)GetProcAddress(cb,"RoInitialize");if(ri)ri(1);
 if(gf){const wchar_t*n=L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";HSTRING h=0;WindowsCreateString(n,(UINT32)wcslen(n),&h);IMgrS*s=0;if(SUCCEEDED(gf(h,I_MgrS,(void**)&s))&&s){IUnknown*op=0;if(SUCCEEDED(s->Request(&op)))mgr=(IMgr*)wait(op,3000);s->Release();}WindowsDeleteString(h);}
 Media last;wstring key;int n=0;int ac=-1;bool mic=false,dl=false;NetS net;int offN=0;wstring dlPath;wchar_t dir[MAX_PATH]=L"";{PWSTR p=0;static const GUID DLG={0x374DE290,0x123F,0x4565,{0x91,0x64,0x39,0xC4,0x92,0x5E,0x46,0x7B}};if(SUCCEEDED(SHGetKnownFolderPath(DLG,0,0,&p))){wcscpy_s(dir,p);CoTaskMemFree(p);}}
 while(!quit){
  if(mgr){ISess*s=0;mgr->Current(&s);Media m;if(s){m.art=last.art;m.tint=last.tint;m.sum=last.sum;int c=cmd;cmd=-1;if(c>=0){IUnknown*op=0;HRESULT hr=c==0?s->Toggle(&op):c==1?s->Next(&op):c==2?s->Prev(&op):s->Seek((INT64)(cmdV*1e7),&op);if(SUCCEEDED(hr)&&op){IAsyncInfo*i=0;if(SUCCEEDED(op->QueryInterface(__uuidof(IAsyncInfo),(void**)&i))){AsyncStatus q=Started;for(int k=0;k<100&&q==Started;k++){i->get_Status(&q);Sleep(5);}i->Release();}op->Release();}Sleep(120);}readMedia(s,m,key);s->Release();}else key.clear();
   if(m.have!=last.have||m.playing!=last.playing||m.title!=last.title||m.artist!=last.artist||m.sum!=last.sum||fabs(m.dur-last.dur)>.5||fabs((m.pos)-(last.pos+(last.playing?(m.at-last.at)/1000.:0)))>1.5){last=m;PostMessageW(wnd,WM_MEDIA,0,(LPARAM)new Media(m));}}
  if(n%2==0){bool ph=false;wstring nm;audioDev(&ph,&nm);if(ph)post(2,nm);SYSTEM_POWER_STATUS p;if(GetSystemPowerStatus(&p)&&p.BatteryFlag!=128&&p.BatteryFlag!=255){if(ac>=0&&ac!=p.ACLineStatus)post(1,L"",p.ACLineStatus?p.BatteryLifePercent:-(double)p.BatteryLifePercent-1);ac=p.ACLineStatus;}
  }
  if(dir[0]&&(dl||n%2==0)){DlState d=downloads(dir);if(d.path.size()){dl=true;dlPath=d.path;post(5,d.path+L"|"+d.name,d.mb,d.rate);}else if(dl){dl=false;wstring done;if(GetFileAttributesW(dlPath.c_str())==INVALID_FILE_ATTRIBUTES)done=newest(dir);post(6,done);}}
  {NetS c=netNow(false);if(c.kind==0){if(net.kind!=0&&(net.kind<0||++offN>=4)){net=c;post(8,L"",0);}}else if(c.kind==9){offN=0;if(net.kind<=0||n%15==0){c=netNow(true);if(c.kind!=net.kind||c.name!=net.name){net=c;post(8,c.name,c.kind);}}}}
  if(n%3==0){wstring w;bool m=micScan(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\microphone",w);if(m!=mic){mic=m;post(m?3:4,w);}}
  n++;WaitForSingleObject(wake,1000);
 }
 if(ev)ev->UnregisterControlChangeNotify(&vc);if(mgr)mgr->Release();CoUninitialize();return 0;}
void mediaStart(HWND h){wnd=h;wake=CreateEventW(0,0,0,0);th=CreateThread(0,256*1024,run,0,STACK_SIZE_PARAM_IS_A_RESERVATION,0);}
void mediaStop(){quit=true;SetEvent(wake);WaitForSingleObject(th,2500);}
void mediaCmd(int c,double v){cmdV=v;cmd=c;SetEvent(wake);}
