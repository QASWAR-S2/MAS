// The update from inside MAS. The note (update.txt): "MAS1 <signature>" on the first line, then JSON. The signature is ECDSA P-256 over the exact bytes after the first line; its private half exists only on the owner's PC.
#include "upd.h"
#include "share.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <atomic>
#if defined(MASTEST)&&!defined(REALKEY) // REALKEY: a test build with the real key, to see that a note signed with the test key is refused
#include "test/updkey-test.inc"
#else
#include "updkey.inc" // written by updkey.py from update-key.pub; empty while there is no real key, and then the whole feature is off
#endif
struct Man{string v,sha,date,min;double size=0;vector<string> ar,en;};
static string running(){
#ifdef MASTEST
 char b[20];DWORD n=GetEnvironmentVariableA("MAS_VERS",b,20);if(n&&n<20)return b;
#endif
 return MAS_VER;}
static bool verOk(const string&v){int d=0,k=0;for(size_t i=0;i<v.size();i++){if(v[i]=='.'){if(!k)return false;d++;k=0;}else if(isdigit((unsigned char)v[i])){if(++k>4)return false;}else return false;}return d==2&&k>0;}
static int cmpV(const string&a,const string&b){int x[3]={},y[3]={};sscanf(a.c_str(),"%d.%d.%d",x,x+1,x+2);sscanf(b.c_str(),"%d.%d.%d",y,y+1,y+2);for(int i=0;i<3;i++)if(x[i]!=y[i])return x[i]<y[i]?-1:1;return 0;}
static string un64(const string&s){DWORD n=0;string r;if(s.size()>400||!CryptStringToBinaryA(s.c_str(),(DWORD)s.size(),CRYPT_STRING_BASE64,0,&n,0,0))return r;r.resize(n);if(!CryptStringToBinaryA(s.c_str(),(DWORD)s.size(),CRYPT_STRING_BASE64,(BYTE*)&r[0],&n,0,0))return"";r.resize(n);return r;}
struct Sha{BCRYPT_ALG_HANDLE a=0;BCRYPT_HASH_HANDLE h=0;Sha(){if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,0,0)==0)BCryptCreateHash(a,&h,0,0,0,0,0);}~Sha(){if(h)BCryptDestroyHash(h);if(a)BCryptCloseAlgorithmProvider(a,0);}void add(const void*p,size_t n){if(h)BCryptHashData(h,(PUCHAR)p,(ULONG)n,0);}string end(){string r(32,0);return h&&BCryptFinishHash(h,(PUCHAR)&r[0],32,0)==0?r:"";}};
static string hexOf(const string&b){static const char*H="0123456789abcdef";string r;for(unsigned char c:b){r+=H[c>>4];r+=H[c&15];}return r;}
static bool haveKey(){return UPD_PUB[0]!=0;}
static bool signedBy(const string&body,const string&sig){string p=un64(UPD_PUB);if(p.size()!=64||sig.size()!=64)return false;Sha s;s.add(body.data(),body.size());string d=s.end();if(d.size()!=32)return false;ULONG h[2]={BCRYPT_ECDSA_PUBLIC_P256_MAGIC,32};string k((char*)h,8);k+=p;
 BCRYPT_ALG_HANDLE a=0;BCRYPT_KEY_HANDLE q=0;bool ok=false;if(BCryptOpenAlgorithmProvider(&a,BCRYPT_ECDSA_P256_ALGORITHM,0,0)==0){if(BCryptImportKeyPair(a,0,BCRYPT_ECCPUBLIC_BLOB,&q,(PUCHAR)&k[0],(ULONG)k.size(),0)==0){ok=BCryptVerifySignature(q,0,(PUCHAR)&d[0],32,(PUCHAR)&sig[0],64,0)==0;BCryptDestroyKey(q);}BCryptCloseAlgorithmProvider(a,0);}return ok;}
static bool isDate(const string&d){if(d.size()!=16||d[4]!='-'||d[7]!='-'||d[10]!=' '||d[13]!=':')return false;for(int i=0;i<16;i++)if(i!=4&&i!=7&&i!=10&&i!=13&&!isdigit((unsigned char)d[i]))return false;return true;}
static bool readNote(const string&raw,Man&m){size_t e=raw.find('\n');if(raw.rfind("MAS1 ",0)!=0||e==string::npos||e>200||raw.size()>65536)return false;string sg=raw.substr(5,e-5);while(sg.size()&&(sg.back()=='\r'||sg.back()==' '))sg.pop_back();string body=raw.substr(e+1);if(!signedBy(body,un64(sg)))return false;
 json j=json::parse(body,nullptr,false);if(!j.is_object())return false;m.v=S(j,"v");m.sha=S(j,"sha256");m.date=S(j,"date");m.min=S(j,"min","0.0.0");m.size=N(j,"size",0);if(!verOk(m.v)||!verOk(m.min)||!isDate(m.date)||m.sha.size()!=64||m.size<10000||m.size>200e6)return false;for(char c:m.sha)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;
 for(auto k:{"ar","en"}){auto i=j.find(k);if(i!=j.end()&&i->is_array())for(auto&x:*i)if(x.is_string()&&x.get<string>().size()<400){auto&l=k[0]=='a'?m.ar:m.en;if(l.size()<12)l.push_back(x.get<string>());}}return true;}
// ---- what is remembered: update.json. The note is kept as it came and checked again each time, so this file is never believed
static json st=json::object();static Man man;static bool have=false,inited=false;static wstring stFile(){return dataDir()+L"\\update.json";}
static void saveSt(){string b=st.dump(-1,' ',false,json::error_handler_t::replace);wstring t=stFile()+L".tmp";HANDLE h=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(h==INVALID_HANDLE_VALUE)return;DWORD w=0;bool ok=WriteFile(h,b.data(),(DWORD)b.size(),&w,0)&&w==b.size();CloseHandle(h);if(ok)MoveFileExW(t.c_str(),stFile().c_str(),MOVEFILE_REPLACE_EXISTING);}
static double now(){return unixNow();}   // ms
static bool on(){return haveKey()&&B(cfg("notch"),"upd",true);}
enum Stage{U_IDLE,U_CHECK,U_DOWN,U_READY,U_INST};static Stage stage=U_IDLE;static string err;static int pct=0;static bool fromNotch=false,said=false,manual=false;static ULONGLONG bornAt=0,tryAt=0,askT=0;static int fails=0;
static std::atomic<bool> stopD{false};static HANDLE hold=INVALID_HANDLE_VALUE;static wstring setup;
static wstring vTx(const string&v){string s=v;if(s.size()>4&&s.substr(s.size()-2)==".0")s=s.substr(0,s.size()-2);return W(s);}
static bool tooOld(){return have&&cmpV(running(),man.min)<0;}
static void tell(){HWND d=FindWindowW(DASH_CLASS,0);
#ifndef MASTEST
 if(!d)return;
#endif
 static const char*T[]={"","check","down","ready","inst"};json o={{"op","_upd"},{"on",haveKey()},{"cur",running()},{"st",T[stage]},{"pct",pct},{"err",err},{"last",N(st,"last",0)},{"later",N(st,"later",0)}};if(have){o["v"]=man.v;o["size"]=man.size;o["date"]=man.date;o["ar"]=man.ar;o["en"]=man.en;o["old"]=tooOld();}if(st.contains("news"))o["news"]=st["news"];
#ifdef MASTEST
 {FILE*f=_wfopen((dataDir()+L"\\upd-test.txt").c_str(),L"a");if(f){fprintf(f,"%s\n",o.dump().c_str());fclose(f);}}
#endif
 if(d)sendJson(d,o);}
static wstring updDir(){return dataDir()+L"\\Update";}
static void wipe(){wstring f=updDir();WIN32_FIND_DATAW w;HANDLE h=FindFirstFileW((f+L"\\*").c_str(),&w);if(h==INVALID_HANDLE_VALUE)return;do{wstring n=w.cFileName;if(n==L"."||n==L"..")continue;wstring p=f+L"\\"+n;if(w.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){DeleteFileW((p+L"\\MAS-Setup.exe").c_str());RemoveDirectoryW(p.c_str());}else DeleteFileW(p.c_str());}while(FindNextFileW(h,&w));FindClose(h);RemoveDirectoryW(f.c_str());}
static void letGo(){if(hold!=INVALID_HANDLE_VALUE){CloseHandle(hold);hold=INVALID_HANDLE_VALUE;}wipe();}
// ---- the two fetches, each in a short-lived thread
struct Res{int k=0;string raw,err;HANDLE h=INVALID_HANDLE_VALUE;wstring path;int pct=0;};struct Job{Man m;};
static bool get(const wstring&name,const std::function<bool(const char*,size_t)>&f,int&code){code=0;bool ok=false;HINTERNET s=(HINTERNET)webSession();if(!s)return false;wstring host=L"raw.githubusercontent.com",path=L"/QASWAR-S2/MAS/main/download/"+name;int port=443;bool tls=true;
#ifdef MASTEST
 wchar_t b[60];DWORD n=GetEnvironmentVariableW(L"MAS_UPD",b,60);if(n&&n<60){host=b;size_t c=host.find(L':');port=_wtoi(host.c_str()+c+1);host=host.substr(0,c);path=L"/"+name;tls=false;}
#endif
 HINTERNET k=WinHttpConnect(s,host.c_str(),(INTERNET_PORT)port,0),r=k?WinHttpOpenRequest(k,L"GET",path.c_str(),0,0,0,WINHTTP_FLAG_REFRESH|(tls?WINHTTP_FLAG_SECURE:0)):0;
 if(r){WinHttpSetTimeouts(r,8000,10000,15000,30000);if(WinHttpSendRequest(r,0,0,0,0,0,0)&&WinHttpReceiveResponse(r,0)){DWORD v=0,z=4;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&v,&z,0);code=(int)v;if(v==200){ok=true;vector<char> b(65536);for(;;){DWORD q=0;if(!WinHttpReadData(r,b.data(),(DWORD)b.size(),&q)){ok=false;break;}if(!q)break;if(!f(b.data(),q)){ok=false;break;}}}}WinHttpCloseHandle(r);}if(k)WinHttpCloseHandle(k);return ok;}
static void send(Res*r){if(!PostMessageW(g_isl,WM_UPD,0,(LPARAM)r)){if(r->h!=INVALID_HANDLE_VALUE)CloseHandle(r->h);delete r;}}
static DWORD WINAPI checkRun(void*){Res*r=new Res;int c=0;if(!get(L"update.txt",[&](const char*p,size_t n){r->raw.append(p,n);return r->raw.size()<=65536;},c))r->err=c==404?"none":"net";send(r);return 0;}
static DWORD WINAPI downRun(void*p){Man m=((Job*)p)->m;delete(Job*)p;Res*r=new Res;r->k=1;BYTE q[8];BCryptGenRandom(0,q,8,BCRYPT_USE_SYSTEM_PREFERRED_RNG);wstring dir=updDir();CreateDirectoryW(dir.c_str(),0);dir+=L"\\"+W(hexOf(string((char*)q,8)));CreateDirectoryW(dir.c_str(),0);wstring f=dir+L"\\MAS-Setup.exe";
 HANDLE h=CreateFileW(f.c_str(),GENERIC_WRITE,0,0,CREATE_NEW,0,0);if(h==INVALID_HANDLE_VALUE){r->err="disk";send(r);return 0;}double got=0;int last=-1,c=0;bool full=false;
 bool ok=get(L"MAS-Setup.exe?v="+W(m.v)+L"-"+W(m.sha.substr(0,8)),[&](const char*b,size_t n){if(stopD||got+n>m.size)return false;DWORD w=0;if(!WriteFile(h,b,(DWORD)n,&w,0)||w!=n){full=true;return false;}got+=n;int a=(int)(got*100/m.size);if(a!=last){last=a;Res*x=new Res;x->k=2;x->pct=a;send(x);}return true;},c);FlushFileBuffers(h);CloseHandle(h);
 if(stopD)r->err="stop";else if(full)r->err="disk";else if(!ok&&got<m.size)r->err="net";else{ // from here on the file is held open for reading only: until the installer runs from it nobody can write to it, replace it or move it away
  HANDLE g=CreateFileW(f.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(g==INVALID_HANDLE_VALUE)r->err="disk";else{Sha s;vector<char> b(1<<18);DWORD n=0;double z=0;while(ReadFile(g,b.data(),(DWORD)b.size(),&n,0)&&n){s.add(b.data(),n);z+=n;}if(z==m.size&&hexOf(s.end())==m.sha){r->h=g;r->path=f;}else{CloseHandle(g);r->err=z<m.size?"net":"bad";}}}
 send(r);return 0;}
static void go(LPTHREAD_START_ROUTINE f,void*p){HANDLE t=CreateThread(0,0,f,p,0,0);if(t)CloseHandle(t);}
static void check(bool man_){if(stage!=U_IDLE||!haveKey())return;stage=U_CHECK;manual=man_;err.clear();go(checkRun,0);tell();}
// what the signed note says is weighed against what runs and against the newest one ever seen: an old note played back again is not news
static string weigh(const string&raw){Man m;if(!readNote(raw,m))return"bad";string sv=S(st,"seenV"),sd=S(st,"seenD");if(verOk(sv)){int c=cmpV(m.v,sv);if(c<0||(c==0&&m.date<sd))return"bad";}st["seenV"]=m.v;st["seenD"]=m.date;if(cmpV(m.v,running())<=0){have=false;st.erase("raw");return"";}if(!have||man.v!=m.v)st["later"]=0;man=m;have=true;st["raw"]=raw;return"";}
static DWORD WINAPI waitRun(void*h){WaitForSingleObject((HANDLE)h,INFINITE);DWORD c=1;GetExitCodeProcess((HANDLE)h,&c);CloseHandle((HANDLE)h);Res*r=new Res;r->k=3;r->pct=(int)c;send(r);return 0;}
static wstring keepTx(){return g_en?L"The update did not finish. MAS is still "+vTx(running()):L"ما اكتمل التحديث. ماس شغال على "+vTx(running());}
static void install(){if(stage!=U_READY||hold==INVALID_HANDLE_VALUE)return;HWND d=FindWindowW(DASH_CLASS,0);stage=U_INST;st["going"]={{"v",man.v},{"from",running()},{"ar",man.ar},{"en",man.en}};st.erase("news");saveSt();tell();if(fromNotch)updEv(-9,g_en?L"Installing MAS "+vTx(man.v):L"نثبّت ماس "+vTx(man.v),L_(L"يقفل لحظة ويرجع لحاله",L"It closes for a moment and comes back"));
 if(d&&!IsWindowVisible(d))d=0; /* the hidden one of the chat does not have to come back */wstring cl=L"\""+setup+L"\" /S /UPDATE"+(d?L" /APP":L"");wchar_t sys[MAX_PATH];GetSystemDirectoryW(sys,MAX_PATH);STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};BOOL ok=CreateProcessW(setup.c_str(),&cl[0],0,0,FALSE,CREATE_BREAKAWAY_FROM_JOB,0,sys,&si,&pi);if(!ok){cl=L"\""+setup+L"\" /S /UPDATE"+(d?L" /APP":L"");ok=CreateProcessW(setup.c_str(),&cl[0],0,0,FALSE,0,0,sys,&si,&pi);}
 if(!ok){Res r;r.k=3;r.pct=99;updDone(new Res(r));return;}CloseHandle(pi.hThread);go(waitRun,pi.hProcess);}
bool updAt(){return stage==U_READY;}
// the session and what is being typed come first. The open window answers by itself when nothing in it is unsaved
static void ready(){HWND d=FindWindowW(DASH_CLASS,0);if(fx.on){if(d&&!fromNotch)sendJson(d,{{"op","_updAsk"},{"why","focus"}});else updEv(-8,L"",L"");return;}if(d&&!IsIconic(d)){askT=GetTickCount64()+5000;sendJson(d,{{"op","_updAsk"},{"why","save"}});return;}install();}
void updDone(void*p){Res*r=(Res*)p;if(r->k==0){stage=U_IDLE;string e=r->err;if(e.empty())e=weigh(r->raw);if(e.empty()){st["last"]=now();fails=0;tryAt=0;saveSt();}else{fails++;tryAt=GetTickCount64()+3600000ull*min(6,fails);}err=manual?e:"";tell();}
 else if(r->k==2){if(stage==U_DOWN){pct=r->pct;tell();if(fromNotch)updEv(-9,g_en?L"Downloading MAS "+vTx(man.v):L"ينزّل ماس "+vTx(man.v),std::to_wstring(pct)+L"%");}}
 else if(r->k==1){if(r->err.size()){stage=U_IDLE;err=r->err=="stop"?"":r->err;letGo();tell();if(fromNotch){updEv(1,L"",L"");if(err.size())updEv(0,err=="net"?L_(L"انقطع التنزيل. جرب بعد شوي",L"The download stopped. Try again later"):err=="disk"?L_(L"ما قدر ماس يحفظ الملف. شيّك مساحة القرص",L"MAS could not save the file. Check disk space"):L_(L"الملف اللي نزل مو سليم، وما شغّلناه",L"The file that came is not right, so it was not run"),L"");}}else{hold=r->h;r->h=INVALID_HANDLE_VALUE;setup=r->path;stage=U_READY;pct=100;tell();ready();}}
 else if(r->k==3){ // the installer ended and this MAS is still here: nothing was replaced
  stage=U_IDLE;err="inst";st.erase("going");saveSt();letGo();tell();updEv(1,L"",L"");updEv(0,keepTx(),L"");}
 if(r->h!=INVALID_HANDLE_VALUE)CloseHandle(r->h);delete r;}
void updCmd(const json&j){string a=S(j,"a");updInit();if(a=="view"){tell();return;}if(a=="seen"){st.erase("news");saveSt();return;}if(!haveKey())return;
 if(a=="check")check(true);
 else if(a=="later"){st["later"]=now()+3*86400e3;saveSt();tell();}
 else if(a=="stop"){if(stage==U_DOWN)stopD=true;else if(stage==U_READY){stage=U_IDLE;letGo();tell();if(fromNotch)updEv(1,L"",L"");}}
 else if(a=="go"){if(!have||tooOld()||stage>=U_DOWN)return;if(stage==U_CHECK)return;fromNotch=B(j,"notch",false);HWND d=FindWindowW(DASH_CLASS,0);if(fx.on&&!B(j,"ok",false)){if(d&&!fromNotch)sendJson(d,{{"op","_updAsk"},{"why","focus"}});else updEv(-8,L"",L"");return;}if(fx.on)fxStop();err.clear();pct=0;stopD=false;letGo();st.erase("later");saveSt();stage=U_DOWN;tell();if(fromNotch)updEv(-9,g_en?L"Downloading MAS "+vTx(man.v):L"ينزّل ماس "+vTx(man.v),L"0%");go(downRun,new Job{man});}
 else if(a=="install"){askT=0;if(stage!=U_READY)return;if(fx.on){if(!B(j,"ok",false)){ready();return;}fxStop();}install();}
 else if(a=="hold")askT=0;} // the window has something unsaved: it calls back when that is done
void updInit(){if(inited)return;inited=true;bornAt=GetTickCount64();HANDLE h=CreateFileW(stFile().c_str(),GENERIC_READ,7,0,OPEN_EXISTING,0,0);if(h!=INVALID_HANDLE_VALUE){DWORD n=GetFileSize(h,0),g=0;string b(n<200000?n:0,0);if(b.size())ReadFile(h,&b[0],(DWORD)b.size(),&g,0);CloseHandle(h);json j=json::parse(b,nullptr,false);if(j.is_object())st=j;}
 if(st.contains("raw")&&st["raw"].is_string()&&haveKey()){Man m;if(readNote(S(st,"raw"),m)&&cmpV(m.v,running())>0){man=m;have=true;}else st.erase("raw");}
 if(st.contains("going")){json g=st["going"];st.erase("going");if(S(g,"v")==running()){st["news"]={{"v",S(g,"v")},{"ar",g.contains("ar")?g["ar"]:json::array()},{"en",g.contains("en")?g["en"]:json::array()}};said=true;}else{err="inst";said=true;}saveSt();}wipe();}
void updTick(){if(!inited||g_ending)return;ULONGLONG n=GetTickCount64();
 if(said&&n>bornAt+4000){if(!updQuiet())return;said=false;if(err=="inst")updEv(0,keepTx(),L"");else if(st.contains("news")&&!FindWindowW(DASH_CLASS,0))updEv(-10,g_en?L"MAS is now "+vTx(running()):L"تحدّث ماس إلى "+vTx(running()),L_(L"بياناتك مثل ما هي",L"Your data is as it was"));return;}
 if(stage==U_READY&&askT&&n>askT){askT=0;install();return;}
 if(!on()||stage!=U_IDLE)return;ULONGLONG first=75000;
#ifdef MASTEST
 if(GetEnvironmentVariableW(L"MAS_UPD",0,0))first=3000;
#endif
 double t=now(),last=N(st,"last",0);if(n>bornAt+first&&n>=tryAt&&(t-last>86400e3||last>t+3600e3)){tryAt=n+3600000;check(false);return;}
 if(have&&!tooOld()&&t>=N(st,"later",0)&&(S(st,"shownV")!=man.v||t-N(st,"shown",0)>3*86400e3)&&updQuiet()){st["shownV"]=man.v;st["shown"]=t;saveSt();wstring w;auto&l=g_en?man.en:man.ar;if(l.size())w=W(l[0]);updEv(-7,g_en?L"MAS "+vTx(man.v)+L" is out":L"نزل ماس "+vTx(man.v),w.size()?w:wstring(L_(L"تحديث جديد",L"A new version")));}}
