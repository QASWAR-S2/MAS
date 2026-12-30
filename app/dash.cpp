#include "common.h"
#include "wv2.h"
#include <wincrypt.h>
#include <propsys.h>
#include <propkey.h>
#include <propvarutil.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <set>
#include "media.h"
#include <ntsecapi.h>
static HWND wnd;static IWVController*ctl;static IWV*web;static bool ready;static std::vector<string>q;
static HBRUSH bg;static string goTo;static bool eng=false;static ULONGLONG aiAt=0;static int aiSt=0; // eng: started by a question in the notch and not shown; it leaves by itself. aiAt: the last sign of the chat
#define RT (g_en?0:MB_RTLREADING|MB_RIGHT)
static void post(const json&j){string s=j.dump(-1,' ',false,json::error_handler_t::replace);if(web&&ready)web->PostWebMessageAsJson(W(s).c_str());else q.push_back(s);}
static void sz(){if(ctl){RECT r;GetClientRect(wnd,&r);ctl->put_Bounds(r);}}
static void fail(const wchar_t*m){if(eng){HWND i=FindWindowW(ISLAND_CLASS,0);if(i)sendJson(i,{{"cmd","ai"},{"a","sh"},{"st",4},{"e",U(L_(L"ما قدرنا نشغّل المحادثة. افتح ماس وجرب منه.",L"The chat could not start. Open MAS and try there."))}});DestroyWindow(wnd);return;}MessageBoxW(wnd,m,L_(L"ماس",L"MAS"),MB_OK|MB_ICONERROR|RT);DestroyWindow(wnd);}
static COLORREF bgc=RGB(7,26,61);static void theme(bool dark,COLORREF c){bgc=c;BOOL d=dark;DwmSetWindowAttribute(wnd,20,&d,sizeof d);DwmSetWindowAttribute(wnd,35,&c,sizeof c);if(bg)DeleteObject(bg);bg=CreateSolidBrush(c);SetClassLongPtrW(wnd,GCLP_HBRBACKGROUND,(LONG_PTR)bg);}
// the icon follows the theme: this window at once, then MAS's own shortcuts (Start, desktop, pinned to the taskbar)
struct IcoT{const wchar_t*n,*r;int ix;};static const IcoT ICOT[]={{L"navy",L"APPICON",0},{L"black",L"ICOBLACK",1},{L"ice",L"ICOICE",2},{L"ivory",L"ICOIVORY",3}};
static int icoIx=-1;
static void lnkIcon(const wstring&f,int ix){IShellLinkW*k=0;if(FAILED(CoCreateInstance(CLSID_ShellLink,0,CLSCTX_INPROC_SERVER,IID_IShellLinkW,(void**)&k)))return;IPersistFile*p=0;if(SUCCEEDED(k->QueryInterface(IID_IPersistFile,(void**)&p))){wchar_t t[MAX_PATH]=L"",i[MAX_PATH]=L"";int o=0;if(SUCCEEDED(p->Load(f.c_str(),STGM_READWRITE))&&SUCCEEDED(k->GetPath(t,MAX_PATH,0,SLGP_RAWPATH))){wchar_t e[MAX_PATH];ExpandEnvironmentStringsW(t,e,MAX_PATH);k->GetIconLocation(i,MAX_PATH,&o);if(!_wcsicmp(e,exePath().c_str())&&(o!=ix||(ix&&!*i))){if(SUCCEEDED(k->SetIconLocation(exePath().c_str(),ix))&&SUCCEEDED(p->Save(0,TRUE)))SHChangeNotify(SHCNE_UPDATEITEM,SHCNF_PATHW,f.c_str(),0);}}p->Release();}k->Release();}
static DWORD WINAPI lnkJob(void*v){int ix=(int)(INT_PTR)v;Sleep(7000);if(ix!=icoIx)return 0; /* after the film; a newer choice has its own turn */if(FAILED(CoInitializeEx(0,COINIT_APARTMENTTHREADED)))return 0;wchar_t b[MAX_PATH];vector<wstring> d;if(SUCCEEDED(SHGetFolderPathW(0,CSIDL_PROGRAMS,0,0,b)))d.push_back(b);if(SUCCEEDED(SHGetFolderPathW(0,CSIDL_DESKTOPDIRECTORY,0,0,b)))d.push_back(b);if(SUCCEEDED(SHGetFolderPathW(0,CSIDL_APPDATA,0,0,b)))d.push_back(wstring(b)+L"\\Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar");for(auto&x:d)for(auto n:{L"\\MAS.lnk",L"\\ماس.lnk"}){wstring f=x+n;if(GetFileAttributesW(f.c_str())!=INVALID_FILE_ATTRIBUTES)lnkIcon(f,ix);}CoUninitialize();return 0;}
static void setIcon(const wstring&n){const IcoT*t=&ICOT[0];for(auto&x:ICOT)if(n==x.n)t=&x;if(t->ix==icoIx)return;icoIx=t->ix;for(int big=0;big<2;big++){HICON i=(HICON)LoadImageW(g_inst,t->r,IMAGE_ICON,GetSystemMetrics(big?SM_CXICON:SM_CXSMICON),GetSystemMetrics(big?SM_CYICON:SM_CYSMICON),0),o=(HICON)SendMessageW(wnd,WM_SETICON,big?ICON_BIG:ICON_SMALL,(LPARAM)i);if(o)DestroyIcon(o);}
 // with a package identity Windows would take the taskbar icon from the package; keep MAS's own
 IPropertyStore*p=0;if(SUCCEEDED(SHGetPropertyStoreForWindow(wnd,__uuidof(IPropertyStore),(void**)&p))&&p){static const GUID F={0x9F4C2855,0x9F79,0x4B39,{0xA8,0xD0,0xE1,0xD4,0x2D,0xE1,0xD5,0xF3}};auto set=[&](DWORD id,const wstring&s){PROPERTYKEY k{F,id};PROPVARIANT v;PropVariantInit(&v);v.vt=VT_LPWSTR;v.pwszVal=(LPWSTR)CoTaskMemAlloc((s.size()+1)*2);memcpy(v.pwszVal,s.c_str(),(s.size()+1)*2);p->SetValue(k,v);PropVariantClear(&v);};set(2,L"\""+exePath()+L"\"");set(3,exePath()+L","+std::to_wstring(t->ix));set(4,L"MAS");set(5,L"MAS.App");p->Release();}
 HANDLE h=CreateThread(0,0,lnkJob,(void*)(INT_PTR)t->ix,0,0);if(h)CloseHandle(h);}
// which film to show: the opening once for every Windows sign-in, the short return after that; none when MAS opens on a chosen place
static ULONGLONG signIn(){HANDLE t=0;ULONGLONG r=0;if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&t))return 0;TOKEN_STATISTICS s;DWORD n=0;if(GetTokenInformation(t,TokenStatistics,&s,sizeof s,&n)){PSECURITY_LOGON_SESSION_DATA d=0;if(LsaGetLogonSessionData(&s.AuthenticationId,&d)==0&&d){r=(ULONGLONG)d->LogonTime.QuadPart;LsaFreeReturnBuffer(d);}if(!r)r=((ULONGLONG)s.AuthenticationId.HighPart<<32)|s.AuthenticationId.LowPart;}CloseHandle(t);return r;}
static bool g_noFilm=false;
static json film(const json&set){if(g_noFilm||(!goTo.empty()&&goTo!="welcome"))return nullptr;g_noFilm=true;wstring f=dataDir()+L"\\signin.txt";ULONGLONG now=signIn(),was=0;if(FILE*h=_wfopen(f.c_str(),L"rb")){fscanf(h,"%llu",&was);fclose(h);}bool in=!now||now!=was;if(now&&in)if(FILE*h=_wfopen(f.c_str(),L"wb")){fprintf(h,"%llu",now);fclose(h);}
 wstring k=themeIcon(set);HRSRC r=FindResourceW(0,(L"FILM"+k+(in?L"IN":L"BACK")).c_str(),RT_RCDATA);if(!r)return nullptr;HGLOBAL g=LoadResource(0,r);DWORD n=SizeofResource(0,r),z=0;CryptBinaryToStringA((BYTE*)LockResource(g),n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,0,&z);string b(z,0);CryptBinaryToStringA((BYTE*)LockResource(g),n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,&b[0],&z);b.resize(z);return{{"w",in?"in":"back"},{"k",U(k)},{"d",b}};}
// while the window is minimised the page is suspended and told to give memory back
static bool resting=false;static void rest(bool on){if(!ctl||!web||on==resting)return;resting=on;static const GUID W3={0xa0d6df20,0x3b92,0x416d,{0xaa,0x0c,0x43,0x7a,0x9c,0x72,0x78,0x57}},W19={0x6921f954,0x79b0,0x437f,{0xa9,0x97,0xc8,0x58,0x11,0x89,0x7c,0x68}};typedef HRESULT(STDMETHODCALLTYPE*F1)(void*,void*);typedef HRESULT(STDMETHODCALLTYPE*F0)(void*);typedef HRESULT(STDMETHODCALLTYPE*FI)(void*,int);IUnknown*x=0;
 if(!on)ctl->put_IsVisible(TRUE);if(SUCCEEDED(web->QueryInterface(W19,(void**)&x))&&x){((FI)(*(void***)x)[120])(x,on?1:0);x->Release();x=0;}if(on)ctl->put_IsVisible(FALSE);if(SUCCEEDED(web->QueryInterface(W3,(void**)&x))&&x){static struct Nop:IUnknown{HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void**p)override{*p=this;return S_OK;}ULONG STDMETHODCALLTYPE AddRef()override{return 2;}ULONG STDMETHODCALLTYPE Release()override{return 1;}virtual HRESULT STDMETHODCALLTYPE Invoke(HRESULT,BOOL){return S_OK;}}nop;if(on)((F1)(*(void***)x)[68])(x,&nop);else((F0)(*(void***)x)[69])(x);x->Release();}if(on)SetProcessWorkingSetSize(GetCurrentProcess(),(SIZE_T)-1,(SIZE_T)-1);else post({{"t","data"},{"data",loadData()},{"startup",startupOn()},{"dir",U(dataDir())},{"mons",GetSystemMetrics(SM_CMONITORS)},{"again",true}});}
static DWORD WINAPI notesJob(void*on){int r=noteSetup(on!=0);if(!r){HWND i=FindWindowW(ISLAND_CLASS,0);if(i){PostMessageW(i,WM_CLOSE,0,0);for(int k=0;k<40&&FindWindowW(ISLAND_CLASS,0);k++)Sleep(100);Sleep(500);}ShellExecuteW(0,L"open",exePath().c_str(),L"--startup",0,SW_SHOWNORMAL);for(int k=0;k<60&&!FindWindowW(ISLAND_CLASS,0);k++)Sleep(100);Sleep(900);}PostMessageW(wnd,WM_APP+5,r,(LPARAM)on);return 0;}
// memory of MAS and of the page engine it started, counted the way Task Manager does (private working set)
static double priv(DWORD pid){HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,0,pid);if(!h)return 0;struct Ex2{PROCESS_MEMORY_COUNTERS_EX a;SIZE_T pws;ULONG64 sh;}x{};x.a.cb=sizeof x;typedef BOOL(WINAPI*F)(HANDLE,void*,DWORD);static F f=(F)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"K32GetProcessMemoryInfo");double r=0;if(f&&f(h,&x,sizeof x)&&x.pws)r=(double)x.pws;else{x.a.cb=sizeof x.a;if(f&&f(h,&x,sizeof x.a))r=(double)min(x.a.PrivateUsage,x.a.WorkingSetSize);}CloseHandle(h);return r/1048576;}
static double restMB=0; // last reading taken while minimised
static double islCpu(DWORD pid){static ULONGLONG lc=0,lt=0;double r=-1;HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,0,pid);if(!h)return r;FILETIME a,b,k,u;if(GetProcessTimes(h,&a,&b,&k,&u)){ULONGLONG c=((ULONGLONG)k.dwHighDateTime<<32|k.dwLowDateTime)+((ULONGLONG)u.dwHighDateTime<<32|u.dwLowDateTime),t=GetTickCount64();SYSTEM_INFO si;GetSystemInfo(&si);if(lt&&t>lt+500&&c>=lc)r=(c-lc)/100./(t-lt)/si.dwNumberOfProcessors;lc=c;lt=t;}CloseHandle(h);return r;}
static json memNow(){DWORD me=GetCurrentProcessId(),ip=0;if(HWND i=FindWindowW(ISLAND_CLASS,0))GetWindowThreadProcessId(i,&ip);std::set<DWORD> t{me};HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);vector<std::pair<DWORD,DWORD>> all;if(s!=INVALID_HANDLE_VALUE){PROCESSENTRY32W e{sizeof e};for(BOOL k=Process32FirstW(s,&e);k;k=Process32NextW(s,&e))all.push_back({e.th32ProcessID,e.th32ParentProcessID});CloseHandle(s);}for(int k=0;k<4;k++)for(auto&x:all)if(t.count(x.second)&&x.first!=ip)t.insert(x.first);double w=0;for(DWORD p:t)w+=priv(p);MEMORYSTATUSEX m{sizeof m};GlobalMemoryStatusEx(&m);double tot=m.ullTotalPhys/1048576.;double n=ip?priv(ip):0;return{{"t","mem"},{"notch",n},{"win",w},{"pct",tot>0?(n+w)*100/tot:0},{"pctN",tot>0?n*100/tot:0},{"rest",restMB},{"cpu",ip?islCpu(ip):-1.},{"tot",tot}};}
// see pick.cpp: the file window runs in a separate process; this side only waits and comes back to life whatever happens to it
static DWORD WINAPI pickWait(void*h){WaitForSingleObject((HANDLE)h,INFINITE);CloseHandle((HANDLE)h);PostMessageW(wnd,WM_APP+6,0,0);return 0;}
static DWORD WINAPI stageJob(void*p){wstring*f=(wstring*)p;json j=stageFile(*f);delete f;j["op"]="_picked";j["why"]="up";sendJson(wnd,j);return 0;}
/* the viewer (fl.js) shows a file from its bytes, which come in pieces of 1.5 MB. The newest request wins: "stop" is a request for nothing.
   Only the copies MAS keeps, or a file on a drive of this PC that the user attached: never a network address, which Windows would sign in to */
static volatile LONG rdNow=0;struct Rd{wstring f;LONG r;ULONGLONG cap;};
static DWORD WINAPI readJob(void*p){Rd*q=(Rd*)p;json j={{"op","_shB"},{"r",q->r}};HANDLE h=CreateFileW(q->f.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,0,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,0);LARGE_INTEGER z{};auto say=[&](const json&x){for(int i=0;i<6&&rdNow==q->r;i++){if(sendJson(wnd,x))return true;Sleep(150);}return false;};
 if(h==INVALID_HANDLE_VALUE||!GetFileSizeEx(h,&z)){j["err"]="none";say(j);}else if(z.QuadPart>FILE_MAX){j["err"]="big";j["z"]=(double)z.QuadPart;say(j);}else{ULONGLONG t=min((ULONGLONG)z.QuadPart,q->cap),o=0;static const DWORD P=1500000;string b,e;j["z"]=(double)z.QuadPart;j["t"]=(double)t;do{DWORD n=(DWORD)min((ULONGLONG)P,t-o),g=0,l=0;b.resize(n);if(n&&(!ReadFile(h,&b[0],n,&g,0)||g!=n)){j["err"]="none";say(j);break;}e.clear();if(n){CryptBinaryToStringA((const BYTE*)b.data(),n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,0,&l);e.resize(l);CryptBinaryToStringA((const BYTE*)b.data(),n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,&e[0],&l);e.resize(l);}j["o"]=(double)o;j["b"]=e;if(!say(j))break;o+=n;}while(o<t);}
 if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);delete q;return 0;}
static bool ownDrive(const wstring&f){if(f.size()<4||f[1]!=L':'||(f[2]!=L'\\'&&f[2]!=L'/'))return false;wchar_t r[4]={f[0],L':',L'\\',0};UINT t=GetDriveTypeW(r);return t==DRIVE_FIXED||t==DRIVE_REMOVABLE||t==DRIVE_CDROM||t==DRIVE_RAMDISK;}
static bool webLink(const wstring&u){return !_wcsnicmp(u.c_str(),L"http://",7)||!_wcsnicmp(u.c_str(),L"https://",8);}
// a file shown in the window may hold links. They open in the browser: the window itself never leaves its own page
static void onNav(IUnknown*,IWVNavArgs*a){LPWSTR p=0;if(FAILED(a->get_Uri(&p))||!p)return;wstring u=p;CoTaskMemFree(p);if(!ready||(!webLink(u)&&_wcsnicmp(u.c_str(),L"file:",5)))return;a->put_Cancel(TRUE);if(webLink(u))openTarget(u);}
static void onFrame(IUnknown*,IWVNavArgs*a){LPWSTR p=0;if(FAILED(a->get_Uri(&p))||!p)return;wstring u=p;CoTaskMemFree(p);if(webLink(u)||!_wcsnicmp(u.c_str(),L"file:",5))a->put_Cancel(TRUE);}
static void onNew(IUnknown*,IWVNewArgs*a){LPWSTR p=0;wstring u;if(SUCCEEDED(a->get_Uri(&p))&&p){u=p;CoTaskMemFree(p);}a->put_Handled(TRUE);if(webLink(u))openTarget(u);}
static bool picking=false;static void pick(const string&why){if(picking||!IsWindow(wnd))return;for(char c:why)if(!islower((unsigned char)c))return;wstring cl=L"\""+exePath()+L"\" --pick="+W(why);STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};AllowSetForegroundWindow(ASFW_ANY);if(!CreateProcessW(exePath().c_str(),&cl[0],0,0,FALSE,0,0,0,&si,&pi))return;AllowSetForegroundWindow(pi.dwProcessId);CloseHandle(pi.hThread);picking=true;HANDLE t=CreateThread(0,0,pickWait,pi.hProcess,0,0);if(t)CloseHandle(t);}
/* files the assistant makes (mf.js): Word, Excel and PowerPoint come from the page in pieces; a PDF is printed by Chromium itself from what the page has laid out for paper, and seen by nobody.
   mdR: which request the bytes belong to */
static string mdB,mdN;static int mdR=-1;static void madeSay(int r,const string&n,size_t z){post({{"t","op"},{"op",{{"op","_ai"},{"k","made"},{"r",r},{"name",n},{"z",(double)z},{"err",n.empty()?"no":""}}}});}
static string unb64(const string&s){DWORD n=0;string b;if(s.empty()||!CryptStringToBinaryA(s.data(),(DWORD)s.size(),CRYPT_STRING_BASE64,0,&n,0,0))return b;b.resize(n);if(!CryptStringToBinaryA(s.data(),(DWORD)s.size(),CRYPT_STRING_BASE64,(BYTE*)&b[0],&n,0,0))n=0;b.resize(n);return b;}
static void onPdf(HRESULT hr,LPCWSTR s){int r=mdR;if(r<0)return;mdR=-1;string b,n;if(SUCCEEDED(hr)&&s){json j=json::parse(U(s),nullptr,false);if(j.is_object())b=unb64(S(j,"data"));}if(b.compare(0,5,"%PDF-")==0)n=saveMade(mdN,b);madeSay(r,n,b.size());}
static void onMade(const json&m){string a=S(m,"a"),nm=S(m,"name");int r=(int)N(m,"r",0);aiAt=GetTickCount64();
 if(a=="put"){size_t o=(size_t)N(m,"o",0),n=(size_t)N(m,"n",0);const string x=S(m,"x");if(!o){mdB.clear();mdR=r;mdN=nm;}if(r!=mdR)return;if(mdB.size()!=o||!n||n>80000000||o+x.size()>n){mdR=-1;mdB.clear();return madeSay(r,"",0);}mdB+=x;if(mdB.size()==n){string b=unb64(mdB);mdB.clear();mdB.shrink_to_fit();mdR=-1;madeSay(r,b.empty()?"":saveMade(mdN,b),b.size());}return;}
 if(a=="pdf"){mdB.clear();mdR=r;mdN=nm;auto h=new Handler<IWVCdpHandler,&IID_CdpH,HRESULT,LPCWSTR>(onPdf);HRESULT hr=web?web->CallDevToolsProtocolMethod(L"Page.printToPDF",L"{\"printBackground\":true,\"preferCSSPageSize\":true,\"displayHeaderFooter\":false}",h):E_FAIL;h->Release();if(FAILED(hr)&&mdR==r){mdR=-1;madeSay(r,"",0);}return;}
 wstring f=madePath(nm);if(f.empty()||GetFileAttributesW(f.c_str())==INVALID_FILE_ATTRIBUTES)post({{"t","err"},{"msg","الملف ما عاد موجود. قل لماس يسويه مرة ثانية."}});else if(a=="open")openMade(nm);else if(a=="save"){SetEnvironmentVariableW(L"MAS_SAVE",f.c_str());pick("save");SetEnvironmentVariableW(L"MAS_SAVE",0);}}
static bool again=false;static void onFail(IUnknown*,IUnknown*){again=true;PostMessageW(wnd,WM_CLOSE,1,0);} // the page engine died: start the window over
static void onMsg(IUnknown*,IWVMsgArgs*a){
 LPWSTR p=0;if(FAILED(a->get_WebMessageAsJson(&p))||!p)return;json m=json::parse(U(p),nullptr,false);CoTaskMemFree(p);if(!m.is_object())return;
 string t=S(m,"t");HWND isl=FindWindowW(ISLAND_CLASS,0);
 if(t=="ready"){ready=true;json d=loadData();g_en=S(O(d,"settings"),"lang","ar")=="en";DWORD li=1;DWORD z=4;RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,0,&li,&z);int mons=GetSystemMetrics(SM_CMONITORS);post({{"t","data"},{"data",d},{"startup",startupOn()},{"sysDark",li==0},{"mons",mons},{"dir",U(dataDir())},{"go",goTo},{"film",film(O(d,"settings"))}});for(auto&x:q)web->PostWebMessageAsJson(W(x).c_str());q.clear();if(isl)sendJson(isl,{{"cmd","fx"}});}
 else if(t=="save"){if(m.contains("data")&&m["data"].is_object()&&m["data"].contains("tasks")){bool ok=saveData(m["data"]);if(isl)PostMessageW(isl,WM_RELOAD,0,0);if(!ok)post({{"t","err"},{"msg","ما انحفظت التغييرات. تأكد من مساحة القرص."}});}}
 else if(t=="theme"){string b=S(m,"bg");DWORD c=b.size()==7?strtoul(b.c_str()+1,0,16):0x071a3d;theme(B(m,"dark",true),RGB(c>>16&255,c>>8&255,c&255));setIcon(W(S(m,"icon","navy")));}
 else if(t=="win"){string a=S(m,"a");POINT p;GetCursorPos(&p);if(a=="drag"||a=="size"){ReleaseCapture();PostMessageW(wnd,WM_NCLBUTTONDOWN,a=="drag"?HTCAPTION:HTTOP,MAKELPARAM(p.x,p.y));}else if(a=="min")ShowWindow(wnd,SW_MINIMIZE);else if(a=="max")ShowWindow(wnd,IsZoomed(wnd)?SW_RESTORE:SW_MAXIMIZE);else if(a=="close")PostMessageW(wnd,WM_CLOSE,0,0);}
 else if(t=="lang"){g_en=B(m,"en",false);SetWindowTextW(wnd,L_(L"ماس",L"MAS"));}
 else if(t=="startup"){setStartup(B(m,"on",true));post({{"t","startup"},{"on",startupOn()}});}
 else if(t=="notes"){HANDLE h=CreateThread(0,0,notesJob,(void*)(INT_PTR)(B(m,"on",true)?1:0),0,0);if(h)CloseHandle(h);}
 else if(t=="mem")post(memNow());
 else if(t=="film"){char b[160];snprintf(b,160,"film %s wait %d frames %d dropped %d longest %d late %d",S(m,"w")=="in"?"in":"back",(int)N(m,"wait",0),(int)N(m,"frames",0),(int)N(m,"dropped",0),(int)N(m,"gap",0),(int)N(m,"late",0));noteLine(b);}
 else if(t=="bye")PostMessageW(wnd,WM_CLOSE,1,0);
 else if(t=="open")openTarget(W(S(m,"target")));
 else if(t=="reveal")ShellExecuteW(0,0,L"explorer.exe",(L"/select,\""+W(S(m,"target"))+L"\"").c_str(),0,SW_SHOWNORMAL);
 else if(t=="dir")ShellExecuteW(0,L"open",dataDir().c_str(),0,0,SW_SHOWNORMAL);
 else if(t=="file"){string a=S(m,"a");if(a=="up"){HANDLE h=CreateThread(0,0,stageJob,new wstring(W(S(m,"path"))),0,0);if(h)CloseHandle(h);}else if(a=="stop")InterlockedExchange(&rdNow,0);else{bool own=S(m,"id").empty();wstring f=own?W(S(m,"path")):filePath(S(m,"id"),S(m,"name"));if(a=="read"){LONG r=(LONG)N(m,"r",1);InterlockedExchange(&rdNow,r);if(own&&!ownDrive(f))f.clear();double c=N(m,"cap",0);HANDLE h=CreateThread(0,0,readJob,new Rd{f,r,c>0?(ULONGLONG)c:FILE_MAX},0,0);if(h)CloseHandle(h);}else if(f.empty()||GetFileAttributesW(f.c_str())==INVALID_FILE_ATTRIBUTES)post({{"t","err"},{"msg","الملف ما وصل جهازك للحين."}});else if(a=="open")openTarget(f);else if(a=="save"){SetEnvironmentVariableW(L"MAS_SAVE",f.c_str());pick("save");SetEnvironmentVariableW(L"MAS_SAVE",0);}else ShellExecuteW(0,0,L"explorer.exe",(L"/select,\""+f+L"\"").c_str(),0,SW_SHOWNORMAL);}}
 else if(t=="made")onMade(m);
 else if(t=="isl"){if(S(O(m,"m"),"cmd")=="ai"){aiAt=GetTickCount64();if(S(O(m,"m"),"a")=="sh")aiSt=(int)N(O(m,"m"),"st",0);}if(!isl){ShellExecuteW(0,L"open",exePath().c_str(),L"--startup",0,SW_SHOWNORMAL);for(int i=0;i<30&&!isl;i++){Sleep(100);isl=FindWindowW(ISLAND_CLASS,0);}}AllowSetForegroundWindow(ASFW_ANY);if(!sendJson(isl,O(m,"m")))post({{"t","err"},{"msg","النوتش مو شغالة. شغّل ماس من جديد."}});}
 else if(t=="export"||t=="folder"||t=="pick")pick(t=="pick"?S(m,"why"):t);
 else if(t=="snapshot"){CopyFileW((dataDir()+L"\\data.json").c_str(),(dataDir()+L"\\before-restore.json").c_str(),FALSE);}
}
static wstring html(){HRSRC r=FindResourceW(0,L"APPHTML",RT_RCDATA);if(!r)return L"";HGLOBAL g=LoadResource(0,r);string s((char*)LockResource(g),SizeofResource(0,r));char b[48];snprintf(b,48,"html,body{background:#%02x%02x%02x}",GetRValue(bgc),GetGValue(bgc),GetBValue(bgc));size_t p=s.find("<style>");if(p!=string::npos)s.insert(p+7,b);return W(s);}
static void onCtl(HRESULT hr,IWVController*c){
 if(!IsWindow(wnd))return;
 if(FAILED(hr)||!c){fail(L"ما قدرت أشغل واجهة العرض (WebView2).\nأعد تشغيل الجهاز وجرب مرة ثانية.");return;}
 ctl=c;c->AddRef();c->get_CoreWebView2(&web);if(!web){fail(L"تعذر فتح لوحة التحكم.");return;}
 IWVController2*c2=0;if(SUCCEEDED(c->QueryInterface(IID_Ctl2,(void**)&c2))){c2->put_DefaultBackgroundColor({255,GetRValue(bgc),GetGValue(bgc),GetBValue(bgc)});c2->Release();}
 IWVSettings*s=0;web->get_Settings(&s);if(s){s->put_AreDevToolsEnabled(FALSE);s->put_AreDefaultContextMenusEnabled(FALSE);s->put_IsStatusBarEnabled(FALSE);s->Release();}
 INT64 tk;auto h=new Handler<IWVMsgHandler,&IID_MsgH,IUnknown*,IWVMsgArgs*>(onMsg);web->add_WebMessageReceived(h,&tk);h->Release();
 {auto f=new Handler<IWVFailHandler,&IID_FailH,IUnknown*,IUnknown*>(onFail);web->add_ProcessFailed(f,&tk);f->Release();}
 {auto n=new Handler<IWVNavHandler,&IID_NavH,IUnknown*,IWVNavArgs*>(onNav);web->add_NavigationStarting(n,&tk);n->Release();auto f=new Handler<IWVNavHandler,&IID_NavH,IUnknown*,IWVNavArgs*>(onFrame);web->add_FrameNavigationStarting(f,&tk);f->Release();auto w=new Handler<IWVNewHandler,&IID_NewH,IUnknown*,IWVNewArgs*>(onNew);web->add_NewWindowRequested(w,&tk);w->Release();}
 sz();web->NavigateToString(html().c_str());c->put_IsVisible(TRUE);if(!eng)c->MoveFocus(0);
}
static void onEnv(HRESULT hr,IWVEnv*e){
 if(FAILED(hr)||!e){fail(L"تعذر تشغيل WebView2 على هذا الجهاز.");return;}
 auto h=new Handler<IWVCtlHandler,&IID_CtlH,HRESULT,IWVController*>(onCtl);e->CreateController(wnd,h);h->Release();
}
#ifdef MASTEST
static const ULONGLONG EIDLE=getenv("MASEIDLE")?atoi(getenv("MASEIDLE")):180000;
#else
static const ULONGLONG EIDLE=180000; // three minutes after the last word its memory goes back
#endif
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_NCCALCSIZE:if(w){ // the page draws its own title bar; keep the native frame on the other three sides for resizing, snapping and the shadow
  RECT&r=((NCCALCSIZE_PARAMS*)l)->rgrc[0];LONG top=r.top;DefWindowProcW(h,m,w,l);r.top=top;if(IsZoomed(h)){UINT d=GetDpiForWindow(h);r.top+=GetSystemMetricsForDpi(SM_CYSIZEFRAME,d)+GetSystemMetricsForDpi(SM_CXPADDEDBORDER,d);}return 0;}break;
 case WM_SIZE:if(w==SIZE_MINIMIZED)SetTimer(h,2,3000,0);else{KillTimer(h,2);rest(false);sz();}return 0;
 case WM_APP+6:picking=false;EnableWindow(h,TRUE);SetForegroundWindow(h);return 0;
 case WM_APP+5:{post({{"t","notes"},{"r",(int)w},{"on",l!=0}});HWND i=FindWindowW(ISLAND_CLASS,0);if(i)sendJson(i,{{"cmd","fx"}});SetForegroundWindow(h);return 0;}
 case WM_MOVE:if(ctl)ctl->NotifyParentWindowPositionChanged();return 0;
 case WM_SETFOCUS:if(ctl)ctl->MoveFocus(0);return 0;
 case WM_GETMINMAXINFO:{UINT d=GetDpiForWindow(h);if(!d)d=96;((MINMAXINFO*)l)->ptMinTrackSize={MulDiv(780,d,96),MulDiv(540,d,96)};return 0;}
 case WM_DPICHANGED:{RECT*r=(RECT*)l;SetWindowPos(h,0,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);return 0;}
 case WM_FRONT:if(eng){eng=false;KillTimer(h,4);ShowWindow(h,SW_SHOW);sz();if(ctl)ctl->MoveFocus(0);}if(IsIconic(h))ShowWindow(h,SW_RESTORE);SetForegroundWindow(h);return 0;
 case WM_COPYDATA:{auto c=(COPYDATASTRUCT*)l;json j=json::parse(string((char*)c->lpData,c->cbData),nullptr,false);if(S(j,"op")=="_picked"){string w=S(j,"why");if(w=="export"||w=="save")post({{"t","err"},{"msg",!B(j,"ok",false)?"ما قدرت أحفظ الملف":w=="save"?"انحفظ الملف":"انحفظت النسخة"}});else if(w=="folder")post({{"t","folder"},{"path",S(j,"target")}});else{string n=S(j,"title");size_t p=n.rfind('.');if(w=="app"&&p!=string::npos)n=n.substr(0,p);if(w=="up"||w=="att"){j["t"]="picked";j.erase("op");post(j);}else post({{"t","picked"},{"why",w},{"target",S(j,"target")},{"title",n},{"data",S(j,"data")}});}return 1;}if(j.is_object()){if(S(j,"op")=="_ai"){aiAt=GetTickCount64();if(resting&&S(j,"k")!="st"){rest(false);SetTimer(h,2,3000,0);}} /* a question from the notch wakes a minimised window, and it goes back to sleep after the answer */if(resting&&S(j,"op").rfind("_",0)!=0)return 0; /* asleep: the notch writes it to disk itself and the page reloads on waking */post({{"t","op"},{"op",j}});return 1;}return 0;}
 case WM_CLOSE: // ask the page to flush unsaved typing first, with a short safety timeout
  if(web&&ready&&!w){post({{"t","closing"}});ShowWindow(h,SW_HIDE);SetTimer(h,1,1500,0);return 0;}
  if(ctl){ctl->Close();ctl->Release();ctl=0;web=0;}DestroyWindow(h);return 0;
 case WM_TIMER:KillTimer(h,w);if(w==4){if(eng){ULONGLONG q=GetTickCount64()-aiAt;bool busy=aiSt==1||aiSt==2||aiSt==5;if(q>(busy?900000ull:EIDLE))PostMessageW(h,WM_CLOSE,0,0);else SetTimer(h,4,5000,0);}return 0;}if(w==2){if(IsIconic(h)){if(!resting&&aiAt&&GetTickCount64()-aiAt<30000){SetTimer(h,2,10000,0);return 0;}rest(true);SetTimer(h,3,12000,0);}return 0;}if(w==3){if(IsIconic(h))restMB=memNow()["win"].get<double>();return 0;}SendMessageW(h,WM_CLOSE,1,0);return 0;
 // Windows is closing: the page saves what is still being typed, then this process leaves at once
 case WM_QUERYENDSESSION:g_ending=true;if(web&&ready)post({{"t","flush"}});return TRUE;
 case WM_ENDSESSION:if(!w){g_ending=false;return 0;}if(web&&ready){post({{"t","flush"}});ULONGLONG t=GetTickCount64()+600;MSG q;while(GetTickCount64()<t){while(PeekMessageW(&q,0,0,0,PM_REMOVE)){TranslateMessage(&q);DispatchMessageW(&q);}MsgWaitForMultipleObjects(0,0,FALSE,20,QS_ALLINPUT);}}TerminateProcess(GetCurrentProcess(),0);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,m,w,l);
}
int runDash(const string&go){goTo=go;if(wcsstr(GetCommandLineW(),L"--engine")){eng=g_noFilm=true;aiAt=GetTickCount64();}if(wcsstr(GetCommandLineW(),L"--wait"))g_noFilm=true;D=json{{"settings",json::object()}};
 WNDCLASSEXW c{sizeof c};c.lpfnWndProc=proc;c.hInstance=g_inst;c.lpszClassName=DASH_CLASS;c.hCursor=LoadCursor(0,IDC_ARROW);c.hIcon=LoadIconW(g_inst,L"APPICON");c.hIconSm=(HICON)LoadImageW(g_inst,L"APPICON",IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0);RegisterClassExW(&c);
 UINT d=GetDpiForSystem();RECT wa;SystemParametersInfoW(SPI_GETWORKAREA,0,&wa,0);
 int ww=min((int)MulDiv(1240,d,96),(int)(wa.right-wa.left)),hh=min((int)MulDiv(800,d,96),(int)(wa.bottom-wa.top));
 wnd=CreateWindowExW(0,DASH_CLASS,L_(L"ماس",L"MAS"),WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,wa.left+(wa.right-wa.left-ww)/2,wa.top+(wa.bottom-wa.top-hh)/2,ww,hh,0,0,g_inst,0);
 {json j=loadData();g_en=S(j["settings"],"lang","ar")=="en";SetWindowTextW(wnd,L_(L"ماس",L"MAS"));theme(themeDark(j["settings"]),themeBg(j["settings"]));setIcon(themeIcon(j["settings"]));}
 SetWindowPos(wnd,0,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);if(eng)SetTimer(wnd,4,5000,0);else{ShowWindow(wnd,SW_SHOW);SetForegroundWindow(wnd);}
 wstring p=exePath();p=p.substr(0,p.find_last_of(L'\\')+1)+L"WebView2Loader.dll";
 HMODULE L=LoadLibraryW(p.c_str());
 typedef HRESULT(STDAPICALLTYPE*F)(PCWSTR,PCWSTR,IUnknown*,IWVEnvHandler*);
 F f=L?(F)(void*)GetProcAddress(L,"CreateCoreWebView2EnvironmentWithOptions"):0;
 wchar_t ad[MAX_PATH];SHGetFolderPathW(0,CSIDL_LOCAL_APPDATA,0,0,ad);wstring ud=wstring(ad)+L"\\MAS\\WebView";SHCreateDirectoryExW(0,ud.c_str(),0);
 SetEnvironmentVariableW(L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS",L"--renderer-process-limit=1 --autoplay-policy=no-user-gesture-required --js-flags=--optimize-for-size --disable-extensions --disable-background-networking --disable-component-update --disable-features=Translate,OptimizationHints,MediaRouter");
 auto h=new Handler<IWVEnvHandler,&IID_EnvH,HRESULT,IWVEnv*>(onEnv);
 if(!f)fail(L"ملف WebView2Loader.dll ناقص. أعد تثبيت ماس.");
 else if(FAILED(f(0,ud.c_str(),0,h))){if(eng)fail(L"");else if(MessageBoxW(wnd,L"لوحة التحكم تحتاج Microsoft Edge WebView2 وهو مو مثبت عندك.\nتبي تفتح صفحة التحميل الرسمية؟",L_(L"ماس",L"MAS"),MB_YESNO|RT)==IDYES)openTarget(L"https://developer.microsoft.com/microsoft-edge/webview2/");DestroyWindow(wnd);}
 h->Release();
 MSG m;while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 if(again&&!eng){static int n=0;(void)n;ShellExecuteW(0,L"open",exePath().c_str(),L"--app --wait",0,SW_SHOWNORMAL);}
 return 0;
}
