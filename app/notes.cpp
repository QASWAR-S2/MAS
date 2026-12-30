// Notifications from other apps, read through Windows' own UserNotificationListener.
// Windows only allows this for an app with a package identity, which the small signed MAS.msix gives to MAS.exe.
// Nothing is stored: a notification lives in memory only while the notch shows it.
#include "media.h"
#include <roapi.h>
#include <winstring.h>
#include <asyncinfo.h>
#include <wincrypt.h>
#include <set>
#include <cstdarg>
#define M(n) virtual HRESULT STDMETHODCALLTYPE n()=0;
#define MO(n) virtual HRESULT STDMETHODCALLTYPE n(IUnknown**)=0;
#define MS(n) virtual HRESULT STDMETHODCALLTYPE n(HSTRING*)=0;
struct IOpN:IInspectable{M(pc)M(gc)virtual HRESULT STDMETHODCALLTYPE GetResults(void**)=0;};
struct IOpI:IInspectable{M(pc)M(gc)virtual HRESULT STDMETHODCALLTYPE GetResults(int*)=0;};
struct IVecV:IInspectable{virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32,IUnknown**)=0;virtual HRESULT STDMETHODCALLTYPE get_Size(UINT32*)=0;};
struct IListener:IInspectable{MO(RequestAccessAsync)virtual HRESULT STDMETHODCALLTYPE GetAccessStatus(int*)=0;M(ac)M(rc)virtual HRESULT STDMETHODCALLTYPE GetNotificationsAsync(UINT32,IUnknown**)=0;};
struct IListenerS:IInspectable{virtual HRESULT STDMETHODCALLTYPE Current(IListener**)=0;};
struct IUserN:IInspectable{MO(Notification)MO(AppInfo)virtual HRESULT STDMETHODCALLTYPE Id(UINT32*)=0;};
struct INotif:IInspectable{M(e0)M(e1)MO(Visual)};
struct IVisual:IInspectable{M(l0)M(l1)M(bi)virtual HRESULT STDMETHODCALLTYPE GetBinding(HSTRING,IUnknown**)=0;};
struct IBindN:IInspectable{M(t0)M(t1)M(l0)M(l1)M(h0)MO(GetTextElements)};
struct ITextN:IInspectable{MS(Text)};
struct IAppI:IInspectable{MS(Id)MS(Aumid)MO(Display)};
struct IDisp:IInspectable{MS(Name)MS(Desc)struct Sz{float w,h;};virtual HRESULT STDMETHODCALLTYPE GetLogo(Sz,IUnknown**)=0;};
#undef M
#undef MO
#undef MS
static const GUID I_LS={0xff6123cf,0x4386,0x4aa3,{0xb7,0x3d,0xb8,0x04,0xe5,0xb6,0x3b,0x23}};
// a short local trail of what happened to each notification: app name and lengths only, never the text
void noteLog(const char*f,...){static int n=0;static CRITICAL_SECTION cs;static bool in=(InitializeCriticalSection(&cs),true);(void)in;EnterCriticalSection(&cs);char b[600];SYSTEMTIME s;GetLocalTime(&s);int l=snprintf(b,600,"%02d:%02d:%02d ",s.wHour,s.wMinute,s.wSecond);va_list a;va_start(a,f);int k=vsnprintf(b+l,590-l,f,a);va_end(a);l=min(588,l+max(0,k));b[l++]='\r';b[l++]='\n';if(n<400){if(!n){WIN32_FILE_ATTRIBUTE_DATA q;wstring p=dataDir()+L"\\notify-log.txt";if(GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&q)&&q.nFileSizeLow>40000)DeleteFileW(p.c_str());}HANDLE h=CreateFileW((dataDir()+L"\\notify-log.txt").c_str(),FILE_APPEND_DATA,3,0,OPEN_ALWAYS,0,0);DWORD w;if(h!=INVALID_HANDLE_VALUE){WriteFile(h,b,l,&w,0);CloseHandle(h);}n++;}LeaveCriticalSection(&cs);}
static HWND wnd;static HANDLE th,wake;static volatile bool quit_,on_;static volatile int st_;
static wstring hs(HSTRING h){UINT32 n=0;const wchar_t*p=WindowsGetStringRawBuffer(h,&n);wstring s(p?p:L"",n);WindowsDeleteString(h);return s;}
static bool done(IUnknown*op,int ms){IAsyncInfo*i=0;if(FAILED(op->QueryInterface(__uuidof(IAsyncInfo),(void**)&i)))return false;AsyncStatus s=Started;for(int k=0;k<ms/10&&!quit_;k++){i->get_Status(&s);if(s!=Started)break;Sleep(10);}i->Release();return s==Completed;}
bool hasIdentity(){typedef LONG(WINAPI*F)(UINT32*,PWSTR);static int r=-1;if(r<0){F f=(F)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetCurrentPackageFullName");UINT32 n=0;LONG e=f?f(&n,0):15700;r=e!=15700&&e!=ERROR_NOT_SUPPORTED&&n>0;}return r;}
int noteState(){return st_;}
static wstring oneLine(wstring s){for(auto&c:s)if(c==L'\n'||c==L'\r'||c==L'\t')c=L' ';return s.substr(0,240);}
static bool read(IUserN*u,Note&o){
 IUnknown*x=0;noteLog("reading");if(SUCCEEDED(u->AppInfo(&x))&&x){IAppI*a=(IAppI*)x;HSTRING h=0;if(SUCCEEDED(a->Aumid(&h)))o.aumid=hs(h);IUnknown*d=0;if(SUCCEEDED(a->Display(&d))&&d){IDisp*p=(IDisp*)d;h=0;if(SUCCEEDED(p->Name(&h)))o.app=hs(h);IUnknown*r=0;static vector<std::pair<wstring,vector<DWORD>>> cache;bool hit=false;for(auto&c:cache)if(c.first==o.aumid){o.logo=c.second;hit=true;}
   if(!hit){Media m;HRESULT g=p->GetLogo({64,64},&r);noteLog("logo %08lx",(long)g);if(SUCCEEDED(g)&&r){thumb(r,m);r->Release();}o.logo=m.art;if(cache.size()>=8)cache.erase(cache.begin());cache.push_back({o.aumid,o.logo});}d->Release();}x->Release();}
 noteLog("app done");x=0;if(FAILED(u->Notification(&x))||!x)return false;IUnknown*v=0;((INotif*)x)->Visual(&v);x->Release();if(!v)return false;HSTRING t=0;WindowsCreateString(L"ToastGeneric",12,&t);IUnknown*b=0;((IVisual*)v)->GetBinding(t,&b);WindowsDeleteString(t);v->Release();if(!b)return false;IUnknown*l=0;((IBindN*)b)->GetTextElements(&l);b->Release();if(!l)return false;IVecV*e=(IVecV*)l;UINT32 n=0;e->get_Size(&n);
 for(UINT32 i=0;i<n&&i<4;i++){IUnknown*q=0;if(FAILED(e->GetAt(i,&q))||!q)continue;HSTRING h=0;if(SUCCEEDED(((ITextN*)q)->Text(&h))){wstring s=oneLine(hs(h));if(s.size()){if(o.title.empty())o.title=s;else o.body+=(o.body.empty()?L"":L" ")+s;}}q->Release();}l->Release();return o.title.size()>0;}
// Asking Windows for the list is the costly part, so it is asked only after its notification store was written to
// (only the store's write time is looked at, never its content), plus once in a while to be safe.
static ULONGLONG stamp(){static wstring d;if(d.empty()){wchar_t p[MAX_PATH];SHGetFolderPathW(0,CSIDL_LOCAL_APPDATA,0,0,p);d=wstring(p)+L"\\Microsoft\\Windows\\Notifications\\wpndatabase.db";}ULONGLONG r=0;for(auto x:{L"-wal",L""}){HANDLE h=CreateFileW((d+x).c_str(),0,7,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)continue;BY_HANDLE_FILE_INFORMATION i;if(GetFileInformationByHandle(h,&i))r=r*31+((ULONGLONG)i.ftLastWriteTime.dwHighDateTime<<32|i.ftLastWriteTime.dwLowDateTime)+i.nFileSizeLow;CloseHandle(h);}return r;}
static DWORD WINAPI run(void*){
 CoInitializeEx(0,COINIT_MULTITHREADED);typedef HRESULT(WINAPI*GF)(HSTRING,REFIID,void**);typedef HRESULT(WINAPI*RI)(int);HMODULE cb=LoadLibraryW(L"combase.dll");GF gf=(GF)(void*)GetProcAddress(cb,"RoGetActivationFactory");RI ri=(RI)(void*)GetProcAddress(cb,"RoInitialize");if(ri)ri(1);
 IListener*L=0;{const wchar_t*n=L"Windows.UI.Notifications.Management.UserNotificationListener";HSTRING h=0;WindowsCreateString(n,(UINT32)wcslen(n),&h);IListenerS*s=0;if(gf&&SUCCEEDED(gf(h,I_LS,(void**)&s))&&s){s->Current(&L);s->Release();}WindowsDeleteString(h);}
 noteLog("start identity=%d listener=%d",hasIdentity(),L!=0);if(!L){st_=0;return 0;}
 int a=0;L->GetAccessStatus(&a);noteLog("access=%d",a);if(a==0){IUnknown*op=0;if(SUCCEEDED(L->RequestAccessAsync(&op))&&op){done(op,60000);op->Release();}}
 std::set<UINT32> seen;bool first=true;int n=0;ULONGLONG st=0,due=0;int more=0;
 while(!quit_){
  if(!on_){first=true;seen.clear();WaitForSingleObject(wake,INFINITE);continue;}
  if(n++%30==0){a=0;L->GetAccessStatus(&a);{int o=st_;st_=a==1?1:2;if(o!=st_||n==1)noteLog("state=%d",st_);}}
  {ULONGLONG s=stamp(),t=GetTickCount64();if(s!=st){st=s;more=2;noteLog("store changed");}bool go=first||more>0||t>=due;if(more)more--;if(!go){WaitForSingleObject(wake,1000);continue;}due=t+20000;}
  if(st_==1){IUnknown*op=0;if(SUCCEEDED(L->GetNotificationsAsync(1,&op))&&op){IVecV*v=0;bool dn=done(op,3000);HRESULT hr=dn?((IOpN*)op)->GetResults((void**)&v):E_ABORT;op->Release();if(!v)noteLog("list failed %08lx",(long)hr);
    if(v){UINT32 c=0;v->get_Size(&c);std::set<UINT32> cur;vector<Note*> out;for(UINT32 i=0;i<c;i++){IUnknown*u=0;if(FAILED(v->GetAt(i,&u))||!u)continue;UINT32 id=0;((IUserN*)u)->Id(&id);cur.insert(id);if(!first&&!seen.count(id)&&out.size()<6){auto*o=new Note;o->id=id;bool ok=read((IUserN*)u,*o);noteLog("new id=%u app=%s ok=%d title=%d body=%d logo=%d",id,U(o->app).c_str(),ok,(int)o->title.size(),(int)o->body.size(),(int)o->logo.size());if(ok)out.push_back(o);else delete o;}u->Release();}v->Release();{static UINT32 lc=~0u;if(lc!=c){lc=c;noteLog("list count=%u first=%d",c,first);}}seen.swap(cur);first=false;for(auto*o:out)PostMessageW(wnd,WM_NOTE,0,(LPARAM)o);}}}
  WaitForSingleObject(wake,st_==1?1000:6000);
 }
 L->Release();CoUninitialize();return 0;}
void notesStart(HWND h){wnd=h;if(!hasIdentity()){st_=0;return;}wake=CreateEventW(0,0,0,0);st_=1;th=CreateThread(0,1024*1024,run,0,STACK_SIZE_PARAM_IS_A_RESERVATION,0);}
void notesEnable(bool b){if(on_==b)return;on_=b;if(wake)SetEvent(wake);}
void notesStop(){quit_=true;if(th){SetEvent(wake);WaitForSingleObject(th,3000);}}
// ---------------------------------------------------------------- activation
// The certificate trusts exactly one file, MAS.msix: it cannot sign others (its private key was destroyed after signing) and it goes to "Trusted People", not to the root authorities.
static PCCERT_CONTEXT cert(){HANDLE f=CreateFileW((exeDir()+L"MAS.cer").c_str(),GENERIC_READ,1,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return 0;BYTE b[8192];DWORD n=0;ReadFile(f,b,sizeof b,&n,0);CloseHandle(f);return CertCreateCertificateContext(X509_ASN_ENCODING|PKCS_7_ASN_ENCODING,b,n);}
static HCERTSTORE store(bool w){return CertOpenStore(CERT_STORE_PROV_SYSTEM_W,0,0,CERT_SYSTEM_STORE_LOCAL_MACHINE|(w?0:CERT_STORE_READONLY_FLAG)|CERT_STORE_OPEN_EXISTING_FLAG,L"TrustedPeople");}
static bool trusted(){PCCERT_CONTEXT c=cert();if(!c)return false;bool r=false;HCERTSTORE s=store(false);if(s){PCCERT_CONTEXT x=CertFindCertificateInStore(s,X509_ASN_ENCODING,0,CERT_FIND_EXISTING,c,0);if(x){r=true;CertFreeCertificateContext(x);}CertCloseStore(s,0);}CertFreeCertificateContext(c);return r;}
int noteTrust(bool on){PCCERT_CONTEXT c=cert();if(!c)return 2;int r=1;HCERTSTORE s=store(true);if(s){if(on){PCCERT_CONTEXT x=0;while((x=CertFindCertificateInStore(s,X509_ASN_ENCODING,0,CERT_FIND_SUBJECT_STR_W,L"MAS Notch",0)))if(!CertDeleteCertificateFromStore(x))break;r=CertAddCertificateContextToStore(s,c,CERT_STORE_ADD_REPLACE_EXISTING,0)?0:1;}else{r=0;PCCERT_CONTEXT x;while((x=CertFindCertificateInStore(s,X509_ASN_ENCODING,0,CERT_FIND_EXISTING,c,0)))if(!CertDeleteCertificateFromStore(x)){r=1;break;}}CertCloseStore(s,0);}CertFreeCertificateContext(c);return r;}
static DWORD runWait(const wchar_t*verb,const wstring&exe,const wstring&args,int ms){SHELLEXECUTEINFOW e{sizeof e};e.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;e.lpVerb=verb;e.lpFile=exe.c_str();e.lpParameters=args.c_str();e.nShow=SW_HIDE;if(!ShellExecuteExW(&e)||!e.hProcess)return 1000+GetLastError();DWORD t=WaitForSingleObject(e.hProcess,ms),c=1;if(t==WAIT_OBJECT_0)GetExitCodeProcess(e.hProcess,&c);CloseHandle(e.hProcess);return c;}
static wstring ps(){wchar_t b[MAX_PATH];GetSystemDirectoryW(b,MAX_PATH);return wstring(b)+L"\\WindowsPowerShell\\v1.0\\powershell.exe";}
static wstring q1(wstring s){for(size_t i=0;(i=s.find(L'\'',i))!=wstring::npos;i+=2)s.insert(i,1,L'\'');return L"'"+s+L"'";}
// 0 ok, 1 the user said no to the Windows prompt, 2 the certificate step failed, 3 Windows refused the package
int noteSetup(bool on){wstring d=exeDir();while(d.size()&&d.back()==L'\\')d.pop_back();
 if(on){if(!trusted()){DWORD r=runWait(L"runas",exePath(),L"--trust",120000);if(r==1000+ERROR_CANCELLED)return 1;if(r||!trusted())return 2;}
  wstring c=L"-NoProfile -NonInteractive -Command \"try{Get-AppxPackage -Name MAS.Notch|Remove-AppxPackage -EA SilentlyContinue;Add-AppxPackage -Path "+q1(d+L"\\MAS.msix")+L" -ExternalLocation "+q1(d)+L" -EA Stop;exit 0}catch{$_|Out-String|Set-Content -Encoding utf8 "+q1(dataDir()+L"\\notify-error.txt")+L";exit 7}\"";
  return runWait(L"open",ps(),c,120000)?3:0;}
 DWORD r=runWait(L"open",ps(),L"-NoProfile -NonInteractive -Command \"Get-AppxPackage -Name MAS.Notch|Remove-AppxPackage\"",60000);if(trusted()){DWORD k=runWait(L"runas",exePath(),L"--untrust",120000);if(k==1000+ERROR_CANCELLED)return 1;}return r?3:0;}
