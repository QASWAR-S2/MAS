// MAS-Phone.exe: iPhone notifications and calls straight over Bluetooth LE, through Apple's own ANCS service.
// A separate small process: a Bluetooth hiccup can never take the notch down, and it closes with it.
// Nothing is stored. phone-log.txt gets app ids and text lengths only. The one thing that may leave the PC is an app id,
// sent to Apple's public App Store lookup to fetch that app's icon once (can be switched off).
#include <windows.h>
#include <unknwn.h>
#include <winhttp.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <deque>
#include <map>
#include <set>
#include <memory>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Devices.Radios.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Bluetooth.Advertisement.h>
#include <winrt/Windows.Devices.Bluetooth.GenericAttributeProfile.h>
using namespace winrt;using namespace Windows::Foundation;using namespace Windows::Devices::Enumeration;using namespace Windows::Devices::Bluetooth;using namespace Windows::Devices::Bluetooth::GenericAttributeProfile;using namespace Windows::Devices::Bluetooth::Advertisement;using namespace Windows::Storage::Streams;
using std::wstring;using std::string;using std::vector;using json=nlohmann::json;using Bytes=vector<uint8_t>;
static const guid ANCS{0x7905F431,0xB5CE,0x4E99,{0xA4,0x0F,0x4B,0x1E,0x12,0x2D,0x00,0xD0}},U_NS{0x9FBF120D,0x6301,0x42D9,{0x8C,0x58,0x25,0xE6,0x99,0xA2,0x1D,0xBD}},U_CP{0x69D1D8F3,0x45E1,0x49A8,{0x98,0x21,0x9B,0xBD,0xFD,0xAA,0xD9,0xD9}},U_DS{0x22EAC6E9,0x24D6,0x4BB5,{0xBE,0x44,0xB3,0x6A,0xCE,0x7C,0x7B,0xFB}};
static CRITICAL_SECTION cs;struct Lock{Lock(){EnterCriticalSection(&cs);}~Lock(){LeaveCriticalSection(&cs);}};
static wstring dir;static HANDLE wake,rxe;static volatile bool quit_=false,icons_=true;static volatile ULONGLONG pairTill=0;
static string U8(const wstring&s){int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),(int)s.size(),0,0,0,0);string r(n,0);WideCharToMultiByte(CP_UTF8,0,s.c_str(),(int)s.size(),&r[0],n,0,0);return r;}
static wstring W8(const string&s){int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),0,0);wstring r(n,0);MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&r[0],n);while(r.size()&&r.back()==0xFFFD)r.pop_back();return r;}
static wstring name8(const string&s){wstring r;for(wchar_t c:W8(s))if(c!=0x200E&&c!=0x200F&&!(c>=0x202A&&c<=0x202E)&&!(c>=0x2066&&c<=0x2069))r+=c;return r;}
static void lg(const wchar_t*f,...){static int n=0;wchar_t b[700];SYSTEMTIME t;GetLocalTime(&t);int k=swprintf(b,700,L"%02d:%02d:%02d ",t.wHour,t.wMinute,t.wSecond);va_list a;va_start(a,f);vswprintf(b+k,690-k,f,a);va_end(a);string s=U8(b)+"\r\n";Lock l;if(n>1500)return;if(!n++){WIN32_FILE_ATTRIBUTE_DATA q;if(GetFileAttributesExW((dir+L"\\phone-log.txt").c_str(),GetFileExInfoStandard,&q)&&q.nFileSizeLow>60000)DeleteFileW((dir+L"\\phone-log.txt").c_str());}HANDLE h=CreateFileW((dir+L"\\phone-log.txt").c_str(),FILE_APPEND_DATA,3,0,OPEN_ALWAYS,0,0);DWORD w;if(h!=INVALID_HANDLE_VALUE){WriteFile(h,s.data(),(DWORD)s.size(),&w,0);CloseHandle(h);}}
static void send(json j){j["cmd"]="phone";HWND h=FindWindowW(L"MASIsland",0);if(!h)return;string s=j.dump(-1,' ',false,json::error_handler_t::replace);COPYDATASTRUCT d{1,(DWORD)s.size(),s.data()};DWORD_PTR r;SendMessageTimeoutW(h,WM_COPYDATA,0,(LPARAM)&d,SMTO_ABORTIFHUNG,4000,&r);}
// 1 no phone paired  2 paired, waiting for it  3 connected  4 connected but not allowed to share  5 no Bluetooth  6 Bluetooth is off
static int st_=0;static string stName;static void state(int s,const wstring&n=L""){if(s==st_&&(n.empty()||U8(n)==stName))return;st_=s;if(n.size())stName=U8(n);lg(L"state %d",s);send({{"ev","st"},{"st",s},{"name",stName}});}
template<class T>static auto wait(T op,int ms,bool&ok)->decltype(op.GetResults()){ok=false;auto st=op.wait_for(std::chrono::milliseconds(ms));if(st==AsyncStatus::Completed){ok=true;return op.GetResults();}if(st==AsyncStatus::Started)op.Cancel();lg(L"async %d",(int)st);if constexpr(std::is_enum_v<decltype(op.GetResults())>)return{};else return nullptr;}
static Bytes bytes(IBuffer const&b){Bytes v(b.Length());if(v.size())DataReader::FromBuffer(b).ReadBytes(v);return v;}
static IBuffer buf(Bytes const&v){DataWriter w;w.WriteBytes(v);return w.DetachBuffer();}

struct Job{int k;uint32_t uid;uint8_t flags,cat;bool yes;}; // k 0 added, 1 removed, 2 action
struct Dev{wstring id;BluetoothLEDevice d{nullptr};GattSession s{nullptr};int ancs=-1;int fails=0;ULONGLONG next=0;};
static std::map<wstring,std::shared_ptr<Dev>> devs;static std::deque<Job> q;static Bytes rx;
static GattDeviceService svc{nullptr};static GattCharacteristic cNS{nullptr},cCP{nullptr},cDS{nullptr};static event_token tNS,tDS;static BluetoothLEDevice cur{nullptr};static volatile bool lost=false;static wstring curId;static ULONGLONG curAt=0;
static std::map<string,wstring> names;static string callId;static wstring callApp;

// ---- icons: one lookup per app, kept in icons\ so it is never asked again
static bool get(const wstring&host,const wstring&path,string&out){bool ok=false;HINTERNET s=WinHttpOpen(L"MAS",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,0,0,0),c=0,r=0;if(s){WinHttpSetTimeouts(s,5000,5000,8000,8000);c=WinHttpConnect(s,host.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0);}if(c)r=WinHttpOpenRequest(c,L"GET",path.c_str(),0,0,0,WINHTTP_FLAG_SECURE);if(r&&WinHttpSendRequest(r,0,0,0,0,0,0)&&WinHttpReceiveResponse(r,0)){DWORD code=0,n=sizeof code;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&code,&n,0);char b[8192];while(code==200&&WinHttpReadData(r,b,sizeof b,&n)&&n&&out.size()<2000000)out.append(b,n);ok=code==200&&out.size();}for(auto h:{r,c,s})if(h)WinHttpCloseHandle(h);return ok;}
static bool safeId(const string&s){if(s.empty()||s.size()>120)return false;for(char c:s)if(!isalnum((unsigned char)c)&&c!='.'&&c!='-'&&c!='_')return false;return s.find("..")==string::npos;}
static bool appleHost(const string&h){static const string e=".mzstatic.com";return h.size()>e.size()&&h.compare(h.size()-e.size(),e.size(),e)==0&&h.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-")==string::npos;}
static wstring iconPath(const string&id){return dir+L"\\icons\\"+W8(id)+L".png";}
static DWORD WINAPI iconJob(void*p){std::unique_ptr<string> id((string*)p);string body,img;bool ans=false;for(auto cc:{L"&country=sa",L""}){body.clear();if(!get(L"itunes.apple.com",L"/lookup?bundleId="+W8(*id)+cc,body))continue;ans=true;json j=json::parse(body,nullptr,false);if(!j.is_object()||!j.contains("results")||!j["results"].is_array()||j["results"].empty())continue;auto&o=j["results"][0];string u=o.contains("artworkUrl100")&&o["artworkUrl100"].is_string()?o["artworkUrl100"].get<string>():"";if(u.rfind("https://",0))continue;size_t e=u.find('/',8);if(e==string::npos)continue;string host=u.substr(8,e-8);if(!appleHost(host))continue;if(get(W8(host),W8(u.substr(e)),img))break;}
 lg(L"icon %ls answered=%d bytes=%d",W8(*id).c_str(),ans,(int)img.size());if(ans){CreateDirectoryW((dir+L"\\icons").c_str(),0);wstring f=img.size()?iconPath(*id):iconPath(*id)+L".none",t=f+L".tmp";HANDLE h=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);DWORD w=0;if(h!=INVALID_HANDLE_VALUE){if(img.size())WriteFile(h,img.data(),(DWORD)img.size(),&w,0);CloseHandle(h);MoveFileExW(t.c_str(),f.c_str(),MOVEFILE_REPLACE_EXISTING);}if(img.size())send({{"ev","icon"},{"id",*id},{"icon",U8(f)}});}return 0;}
static string iconFor(const string&id){if(!safeId(id))return"";WIN32_FILE_ATTRIBUTE_DATA a;wstring f=iconPath(id);bool have=GetFileAttributesExW(f.c_str(),GetFileExInfoStandard,&a);if(have&&a.nFileSizeLow)return U8(f);if(GetFileAttributesExW((f+L".none").c_str(),GetFileExInfoStandard,&a)){FILETIME n;GetSystemTimeAsFileTime(&n);auto t=[](FILETIME x){return(ULONGLONG)x.dwHighDateTime<<32|x.dwLowDateTime;};if(t(n)-t(a.ftLastWriteTime)<14ULL*864000000000ULL)return"";}
 static std::set<string> asked;if(!icons_||asked.count(id))return"";asked.insert(id);if(HANDLE h=CreateThread(0,256*1024,iconJob,new string(id),STACK_SIZE_PARAM_IS_A_RESERVATION,0))CloseHandle(h);return"";}

// ---- ANCS
static bool put(Bytes const&c,int ms=5000){bool ok;auto g=wait(cCP.WriteValueWithResultAsync(buf(c),GattWriteOption::WriteWithResponse),ms,ok);if(!ok||g.Status()!=GattCommunicationStatus::Success){lg(L"write st=%d perr=%d",ok?(int)g.Status():-1,ok&&g.ProtocolError()?(int)g.ProtocolError().Value():-1);return false;}return true;}
static int split(Bytes const&v,size_t p,std::map<int,string>*m){int n=0;while(p+3<=v.size()){size_t l=v[p+1]|v[p+2]<<8;if(p+3+l>v.size())break;if(m)(*m)[v[p]]=string((const char*)v.data()+p+3,l);p+=3+l;n++;}return n;}
static bool ask(Bytes const&c,size_t head,int want,std::map<int,string>&m){{Lock l;rx.clear();}ResetEvent(rxe);if(!put(c))return false;for(int k=0;k<30&&!lost;k++){WaitForSingleObject(rxe,150);Bytes v;{Lock l;v=rx;}if(split(v,head,0)>=want){split(v,head,&m);return true;}}lg(L"no data");return false;}
static void added(Job const&e){Bytes c{0,(uint8_t)e.uid,(uint8_t)(e.uid>>8),(uint8_t)(e.uid>>16),(uint8_t)(e.uid>>24),0,1,160,0,2,120,0,3,0,1};int n=4;if(e.flags&8){c.push_back(6);n++;}if(e.flags&16){c.push_back(7);n++;}std::map<int,string> m;if(!ask(c,5,n,m))return;string id=m[0];
 wstring nm;if(id.size()){auto i=names.find(id);if(i==names.end()){Bytes a{1};a.insert(a.end(),id.begin(),id.end());a.push_back(0);a.push_back(0);std::map<int,string> r;if(ask(a,id.size()+2,1,r))names[id]=name8(r[0]);else names[id]=L"";}nm=names[id];}
 if(e.cat==1&&id.size()){callId=id;callApp=nm;}if(e.cat==2&&id.empty()){id=callId;nm=callApp;}
 lg(L"note %ls cat=%d flags=%02x title=%d sub=%d body=%d",W8(id).c_str(),e.cat,e.flags,(int)m[1].size(),(int)m[2].size(),(int)m[3].size());
 send({{"ev","note"},{"uid",e.uid},{"cat",e.cat},{"quiet",(e.flags&1)!=0},{"id",id},{"app",U8(nm)},{"title",U8(W8(m[1]))},{"sub",U8(W8(m[2]))},{"body",U8(W8(m[3]))},{"yes",U8(name8(m[6]))},{"no",U8(name8(m[7]))},{"icon",iconFor(id)}});}

static void drop(){try{if(cNS)cNS.ValueChanged(tNS);if(cDS)cDS.ValueChanged(tDS);}catch(...){}try{if(svc)svc.Close();}catch(...){}cNS=cCP=cDS=nullptr;svc=nullptr;cur=nullptr;lost=false;Lock l;curId.clear();q.clear();rx.clear();}
// 1 connected, 0 no ANCS or no answer, -1 the phone does not allow it yet
static int attach(Dev&v){bool ok;auto&d=v.d;auto r=wait(d.GetGattServicesForUuidAsync(ANCS,BluetoothCacheMode::Uncached),25000,ok);if(!ok)return 0;lg(L"ancs st=%d n=%d",(int)r.Status(),r.Status()==GattCommunicationStatus::Success?(int)r.Services().Size():-1);if(r.Status()!=GattCommunicationStatus::Success)return 0;if(!r.Services().Size()){v.ancs=0;return 0;}
 v.ancs=1;svc=r.Services().GetAt(0);wait(svc.OpenAsync(GattSharingMode::SharedReadAndWrite),8000,ok);auto cr=wait(svc.GetCharacteristicsAsync(BluetoothCacheMode::Uncached),15000,ok);if(!ok||cr.Status()!=GattCommunicationStatus::Success){drop();return 0;}for(auto const&c:cr.Characteristics()){auto u=c.Uuid();if(u==U_NS)cNS=c;else if(u==U_CP)cCP=c;else if(u==U_DS)cDS=c;}if(!cNS||!cCP||!cDS){drop();return 0;}
 tDS=cDS.ValueChanged([](auto&&,GattValueChangedEventArgs const&a){try{auto b=bytes(a.CharacteristicValue());{Lock l;if(rx.size()<65536)rx.insert(rx.end(),b.begin(),b.end());}SetEvent(rxe);}catch(...){}});
 tNS=cNS.ValueChanged([](auto&&,GattValueChangedEventArgs const&a){try{auto b=bytes(a.CharacteristicValue());if(b.size()<8)return;Job j{b[0]==2?1:0,(uint32_t)b[4]|(uint32_t)b[5]<<8|(uint32_t)b[6]<<16|(uint32_t)b[7]<<24,b[1],b[2],false};if(b[0]==1||(b[0]==0&&(j.flags&4)))return;{Lock l;if(j.k==1){for(auto i=q.begin();i!=q.end();)i=i->k==0&&i->uid==j.uid?q.erase(i):i+1;}if(j.k==0&&j.cat==1)q.push_front(j);else if(q.size()<60)q.push_back(j);}SetEvent(wake);}catch(...){}});
 for(auto*c:{&cDS,&cNS}){auto g=wait(c->WriteClientCharacteristicConfigurationDescriptorWithResultAsync(GattClientCharacteristicConfigurationDescriptorValue::Notify),20000,ok);int pe=ok&&g.ProtocolError()?(int)g.ProtocolError().Value():-1;if(!ok||g.Status()!=GattCommunicationStatus::Success){lg(L"subscribe st=%d perr=%d",ok?(int)g.Status():-1,pe);drop();return pe>=0?-1:0;}}
 cur=d;{Lock l;curId=wstring(d.DeviceId());curAt=GetTickCount64();}return 1;}

// ---- lets the iPhone find the PC as an accessory that wants its notifications; only while there is no link
static GattServiceProvider prov{nullptr};static BluetoothLEAdvertisementPublisher pub{nullptr};static bool adv=false;
static void advertise(bool on){if(on==adv)return;adv=on;lg(L"advert %d",on);if(!on){try{if(prov)prov.StopAdvertising();}catch(...){}try{if(pub)pub.Stop();}catch(...){}prov=nullptr;pub=nullptr;return;}
 try{bool ok;auto r=wait(GattServiceProvider::CreateAsync(guid{0x4d415301,0x7a1b,0x4c2d,{0x9e,0x3f,0x10,0x20,0x30,0x40,0x50,0x60}}),8000,ok);if(ok&&r.Error()==BluetoothError::Success){prov=r.ServiceProvider();GattLocalCharacteristicParameters p;p.CharacteristicProperties(GattCharacteristicProperties::Read);p.ReadProtectionLevel(GattProtectionLevel::EncryptionRequired);p.StaticValue(buf({1}));wait(prov.Service().CreateCharacteristicAsync(guid{0x4d415302,0x7a1b,0x4c2d,{0x9e,0x3f,0x10,0x20,0x30,0x40,0x50,0x60}},p),8000,ok);GattServiceProviderAdvertisingParameters a;a.IsConnectable(true);a.IsDiscoverable(true);prov.StartAdvertising(a);}}catch(hresult_error const&e){lg(L"advert %08x",(unsigned)e.code());}
 try{BluetoothLEAdvertisement a;Bytes s{0xD0,0x00,0x2D,0x12,0x1E,0x4B,0x0F,0xA4,0x99,0x4E,0xCE,0xB5,0x31,0xF4,0x05,0x79};a.DataSections().Append(BluetoothLEAdvertisementDataSection(0x15,buf(s)));pub=BluetoothLEAdvertisementPublisher(a);pub.Start();}catch(hresult_error const&e){lg(L"solicit %08x",(unsigned)e.code());}}

static void refresh(){bool ok;auto l=wait(DeviceInformation::FindAllAsync(BluetoothLEDevice::GetDeviceSelectorFromPairingState(true)),10000,ok);if(!ok)return;std::set<wstring> now;for(auto const&i:l){wstring id(i.Id());now.insert(id);if(devs.count(id))continue;auto o=wait(BluetoothLEDevice::FromIdAsync(i.Id()),10000,ok);if(!ok||!o)continue;auto v=std::make_shared<Dev>();v->id=id;v->d=o;
   o.ConnectionStatusChanged([](BluetoothLEDevice const&x,auto&&){try{bool c=x.ConnectionStatus()==BluetoothConnectionStatus::Connected;lg(L"link %d",c);if(!c){Lock l;if(curId==x.DeviceId())lost=true;}}catch(...){}SetEvent(rxe);SetEvent(wake);});o.GattServicesChanged([](BluetoothLEDevice const&x,auto&&){try{Lock l;if(curId==x.DeviceId()&&GetTickCount64()-curAt>5000)lost=true;}catch(...){}SetEvent(wake);});devs[id]=v;lg(L"paired device added");}
 for(auto i=devs.begin();i!=devs.end();)if(!now.count(i->first)){if(cur&&cur.DeviceId()==i->second->d.DeviceId())drop();try{if(i->second->s)i->second->s.Close();i->second->d.Close();}catch(...){}i=devs.erase(i);}else ++i;
 for(auto&[id,v]:devs){bool con=v->d.ConnectionStatus()==BluetoothConnectionStatus::Connected;if(v->ancs!=1){auto a=wait(v->d.GetGattServicesAsync(BluetoothCacheMode::Cached),12000,ok);if(ok&&a.Status()==GattCommunicationStatus::Success&&a.Services().Size()>1){v->ancs=0;for(auto const&x:a.Services())if(x.Uuid()==ANCS)v->ancs=1;}}
   if(v->ancs==1&&!v->s){auto s=wait(GattSession::FromDeviceIdAsync(v->d.BluetoothDeviceId()),5000,ok);if(ok&&s){if(s.CanMaintainConnection())s.MaintainConnection(true);v->s=s;}}(void)con;}}

static DWORD WINAPI run(void*){bool ini=false;int bad=0;while(!quit_){try{if(!ini){init_apartment(apartment_type::multi_threaded);ini=true;}bool ok;auto a=wait(BluetoothAdapter::GetDefaultAsync(),8000,ok);if(!ok||!a||!a.IsLowEnergySupported()){state(5);WaitForSingleObject(wake,60000);continue;}auto radio=wait(a.GetRadioAsync(),8000,ok);bool per=a.IsPeripheralRoleSupported();ULONGLONG due=0,t0=GetTickCount64();
   while(!quit_){if(radio&&radio.State()!=Windows::Devices::Radios::RadioState::On){drop();advertise(false);state(6);WaitForSingleObject(wake,8000);continue;}
    if(cur&&(lost||cur.ConnectionStatus()!=BluetoothConnectionStatus::Connected)){lg(L"lost");drop();t0=GetTickCount64();due=0;}
    if(!cur){ULONGLONG n=GetTickCount64();if(n>=due){refresh();due=n+(n<pairTill||n-t0<60000?5000:20000);}
     bool any=false,deny=false;wstring who;for(auto&[id,v]:devs){if(v->ancs==0)continue;if(v->ancs==1){any=true;who=wstring(v->d.Name());}if(v->d.ConnectionStatus()!=BluetoothConnectionStatus::Connected||GetTickCount64()<v->next)continue;int r=attach(*v);if(r==1){v->fails=0;lost=false;break;}v->fails++;v->next=GetTickCount64()+std::min<ULONGLONG>(60000,4000*v->fails);if(r<0)deny=true;if(v->ancs==1&&v->fails>=2)deny=true;any|=v->ancs==1;who=wstring(v->d.Name());}
     if(cur){advertise(false);state(3,wstring(cur.Name()));}else{state(deny?4:any?2:1,who);advertise(per&&(any||GetTickCount64()<pairTill));WaitForSingleObject(wake,GetTickCount64()<pairTill||GetTickCount64()-t0<60000?4000:15000);continue;}}
    for(;;){Job j;{Lock l;if(q.empty())break;j=q.front();q.pop_front();}if(lost)break;if(j.k==0)added(j);else if(j.k==1)send({{"ev","gone"},{"uid",j.uid}});else{lg(L"action %d",j.yes);put({2,(uint8_t)j.uid,(uint8_t)(j.uid>>8),(uint8_t)(j.uid>>16),(uint8_t)(j.uid>>24),(uint8_t)(j.yes?0:1)});}}
    WaitForSingleObject(wake,30000);}
  }catch(hresult_error const&e){lg(L"error %08x",(unsigned)e.code());}catch(...){lg(L"error");}
  try{drop();advertise(false);devs.clear();}catch(...){}bad++;if(!quit_)WaitForSingleObject(wake,std::min<DWORD>(60000,3000*bad));}return 0;}
static DWORD WINAPI parent(void*h){WaitForSingleObject(h,INFINITE);ExitProcess(0);}
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_COPYDATA){auto c=(COPYDATASTRUCT*)l;json j=json::parse(string((char*)c->lpData,c->cbData),nullptr,false);if(!j.is_object())return 0;string k=j.value("do","");if(k=="act"){Lock x;q.push_front({2,j.value("uid",0u),0,0,j.value("yes",false)});}else if(k=="pair")pairTill=GetTickCount64()+180000;else if(k=="icons")icons_=j.value("on",true);else if(k=="st")send({{"ev","st"},{"st",st_},{"name",stName}});SetEvent(wake);return 1;}if(m==WM_QUERYENDSESSION)return TRUE;if(m==WM_ENDSESSION){if(w)TerminateProcess(GetCurrentProcess(),0);return 0;}if(m==WM_CLOSE){quit_=true;ExitProcess(0);}return DefWindowProcW(h,m,w,l);}
int WINAPI wWinMain(HINSTANCE i,HINSTANCE,LPWSTR cmd,int){DWORD pid=0;int ic=1;swscanf(cmd,L"%lu %d",&pid,&ic);icons_=ic!=0;HANDLE p=OpenProcess(SYNCHRONIZE,0,pid);if(!p||FindWindowW(L"MASPhone",0))return 1;wchar_t b[MAX_PATH];SHGetFolderPathW(0,CSIDL_LOCAL_APPDATA,0,0,b);dir=wstring(b)+L"\\MAS";InitializeCriticalSection(&cs);wake=CreateEventW(0,0,0,0);rxe=CreateEventW(0,0,0,0);
 WNDCLASSW c{};c.lpfnWndProc=wp;c.hInstance=i;c.lpszClassName=L"MASPhone";RegisterClassW(&c);CreateWindowExW(WS_EX_TOOLWINDOW,L"MASPhone",L"",WS_POPUP,0,0,0,0,0,0,i,0);typedef LONG(WINAPI*F)(UINT32*,PWSTR);F f=(F)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetCurrentPackageFullName");UINT32 n=0;lg(L"start identity=%d",f?f(&n,0)!=15700:0);
 if(HWND t=FindWindowW(L"MASProbe",0))PostMessageW(t,WM_CLOSE,0,0); // the earlier stand-alone test must let go of the phone
 CreateThread(0,0,parent,p,0,0);CreateThread(0,1024*1024,run,0,STACK_SIZE_PARAM_IS_A_RESERVATION,0);SetProcessWorkingSetSize(GetCurrentProcess(),(SIZE_T)-1,(SIZE_T)-1);MSG m;while(GetMessageW(&m,0,0,0)>0)DispatchMessageW(&m);return 0;}
