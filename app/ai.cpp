#include <algorithm>
#include <map>
// «اسأل ماس», the part that knows the secrets. Requests go straight from this PC to OpenAI or Anthropic; what comes back is handed to the page line by line.
// Nothing here runs before the person sets up an account, and nothing connects unless a question is asked or the account card is open.
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <ws2tcpip.h>
#include "ai.h"
#include "share.h"
#include "ver.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <atomic>
#include <memory>
static SRWLOCK lk=SRWLOCK_INIT,rlk=SRWLOCK_INIT;struct Lk{SRWLOCK&l;Lk(SRWLOCK&x):l(x){AcquireSRWLockExclusive(&l);}~Lk(){ReleaseSRWLockExclusive(&l);}}; // lk: the values; rlk: one refresh at a time, as the token changes each time
static json sec=json::object();static std::atomic<bool> has_{false};static bool inited=false; // {host, gpt:{cid,sub,email,at,rt,exp}, claude:{key}}
static wstring file(const wchar_t*n){return dataDir()+L"\\"+n;}
static string slurp(const wstring&f){string b;HANDLE h=CreateFileW(f.c_str(),GENERIC_READ,7,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return b;DWORD n=GetFileSize(h,0),g=0;if(n&&n<8000000){b.resize(n);if(!ReadFile(h,&b[0],n,&g,0)||g!=n)b.clear();}CloseHandle(h);return b;}
static bool spit(const wstring&f,const string&b){wstring t=f+L".tmp";HANDLE h=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(h==INVALID_HANDLE_VALUE)return false;DWORD w=0;bool ok=WriteFile(h,b.data(),(DWORD)b.size(),&w,0)&&w==b.size();FlushFileBuffers(h);CloseHandle(h);if(ok)ok=MoveFileExW(t.c_str(),f.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);if(!ok)DeleteFileW(t.c_str());return ok;}
static string dump(const json&j){return j.dump(-1,' ',false,json::error_handler_t::replace);}
static void keepSec(){has_=S(O(sec,"gpt"),"rt").size()||S(O(sec,"claude"),"key").size();wstring f=file(L"ai.bin");if(sec.empty()){DeleteFileW(f.c_str());return;}string e=dpapi(true,dump(sec));if(e.size())spit(f,e);} // with lk held
bool aiOn(){return has_;}
static bool trial(){return true;} // the page asks whether the choice of ChatGPT is shown
static bool toPage(const json&j){for(int i=0;i<8;i++){HWND d=FindWindowW(DASH_CLASS,0);if(!d)return false;if(sendJson(d,j))return true;Sleep(120);}return false;}
static string busy_,err_;static json models_=json::object(); // what the account card shows
static void tell(){json o={{"op","_ai"},{"k","st"},{"trial",trial()}};{Lk g(lk);const json&q=O(sec,"gpt"),&c=O(sec,"claude");o["gpt"]={{"on",S(q,"rt").size()>0},{"email",S(q,"email")}};string k=S(c,"key");o["claude"]={{"on",k.size()>0},{"tail",k.size()>12?k.substr(k.size()-4):""}};o["busy"]=busy_;o["err"]=err_;o["models"]=models_;}toPage(o);}
static void say(const string&b,const string&e){{Lk g(lk);busy_=b;err_=e;}tell();}
// ---- one request. stop() ends it from another thread: the handle is closed under it
struct Rq{std::atomic<HINTERNET> h{0};std::atomic<bool> off{false};void drop(){HINTERNET x=h.exchange(0);if(x)WinHttpCloseHandle(x);}void stop(){off=true;drop();}};
enum Ho{H_AUTH,H_OAI,H_ANT};
static int call(Ho to,const wchar_t*verb,const string&path,const wstring&head,const string&body,const std::function<bool(const char*,size_t)>&f,Rq&q,int wait=120000){
 wstring host=to==H_AUTH?L"auth.openai.com":to==H_OAI?L"api.openai.com":L"api.anthropic.com";int port=443;bool tls=true;
#ifdef MASTEST
 {wchar_t b[60];DWORD n=GetEnvironmentVariableW(L"MAS_AI",b,60);if(!n||n>=60)return 0;host=b;size_t c=host.find(L':');port=_wtoi(host.c_str()+c+1);host=host.substr(0,c);tls=false;} // a test build never reaches the real ones
#endif
 HINTERNET s=(HINTERNET)webSession();if(!s||q.off)return 0;HINTERNET k=WinHttpConnect(s,host.c_str(),(INTERNET_PORT)port,0);if(!k)return 0;HINTERNET r=WinHttpOpenRequest(k,verb,W(path).c_str(),0,0,0,WINHTTP_FLAG_REFRESH|(tls?WINHTTP_FLAG_SECURE:0));int code=0;DWORD er=0;
 if(r){DWORD red=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;WinHttpSetOption(r,WINHTTP_OPTION_REDIRECT_POLICY,&red,sizeof red);WinHttpSetTimeouts(r,8000,10000,body.size()>500000?180000:30000,wait);q.h=r;if(q.off)q.drop();
  else if(WinHttpSendRequest(r,head.c_str(),(DWORD)-1,(LPVOID)body.data(),(DWORD)body.size(),(DWORD)body.size(),0)&&WinHttpReceiveResponse(r,0)){DWORD v=0,z=4;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&v,&z,0);code=(int)v;z=4;char b[8192];DWORD cl=0,had=0;bool sz=WinHttpQueryHeaders(r,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,0,&cl,&z,0);while(!sz||had<cl){DWORD n=0,g=0;if(q.off||!WinHttpQueryDataAvailable(r,&n)||(n&&!WinHttpReadData(r,b,min<DWORD>(n,sizeof b),&g))){er=GetLastError();code=q.off?0:had?-code:code;break;} /* an empty answer may end this way */if(!g){if(sz)code=-code;break;}had+=g; /* only what is there: a full buffer would hold the answer back */if(!f(b,g)){code=0;break;}}}else er=GetLastError();
  q.drop();}

#ifdef MASTEST
 if(code<=0&&getenv("MAS_AILOG")){FILE*f=fopen(getenv("MAS_AILOG"),"a");fprintf(f,"%s code %d err %lu off %d\n",path.c_str(),code,er,(int)q.off);fclose(f);}
#endif
 WinHttpCloseHandle(k);return code;} // 0: not reached; negative: broke off after that code
static int ask(Ho to,const wchar_t*verb,const string&path,const wstring&head,const string&body,json&out,Rq&q){string t;int c=call(to,verb,path,head,body,[&](const char*p,size_t n){t.append(p,n);return t.size()<2000000;},q,20000);out=json::parse(t,nullptr,false);if(!out.is_object())out=json::object();return c<0?0:c;}
static string enc(const string&s){static const char*H="0123456789ABCDEF";string r;for(unsigned char c:s)if(isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~')r+=(char)c;else{r+='%';r+=H[c>>4];r+=H[c&15];}return r;}
static string form(std::initializer_list<std::pair<const char*,string>> l){string r;for(auto&x:l)r+=(r.empty()?"":"&")+string(x.first)+"="+enc(x.second);return r;}
static const wchar_t*FORM=L"Content-Type: application/x-www-form-urlencoded\r\n";static const char*RES="https://api.openai.com/v1";
static string rnd(int n){string b(n,0);if(BCryptGenRandom(0,(PUCHAR)&b[0],n,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)b.clear();return b;}
static string b64u(const string&b){static const char*A="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";string r;size_t i=0;for(;i+2<b.size();i+=3){unsigned v=(BYTE)b[i]<<16|(BYTE)b[i+1]<<8|(BYTE)b[i+2];for(int s=18;s>=0;s-=6)r+=A[v>>s&63];}if(b.size()-i==1){unsigned v=(BYTE)b[i]<<16;r+=A[v>>18&63];r+=A[v>>12&63];}else if(b.size()-i==2){unsigned v=(BYTE)b[i]<<16|(BYTE)b[i+1]<<8;r+=A[v>>18&63];r+=A[v>>12&63];r+=A[v>>6&63];}return r;}
static string un64u(const string&s){string r;unsigned v=0;int n=0;for(char c:s){int k=c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a'+26:c>='0'&&c<='9'?c-'0'+52:c=='-'||c=='+'?62:c=='_'||c=='/'?63:-1;if(k<0){if(c=='=')break;return"";}v=v<<6|k;n+=6;if(n>=8){n-=8;r+=(char)(v>>n&255);}}return r;}
static string sha(const string&d){BCRYPT_ALG_HANDLE a=0;string r(32,0);bool ok=false;if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,0,0)==0){BCRYPT_HASH_HANDLE h=0;if(BCryptCreateHash(a,&h,0,0,0,0,0)==0){ok=BCryptHashData(h,(PUCHAR)d.data(),(ULONG)d.size(),0)==0&&BCryptFinishHash(h,(PUCHAR)&r[0],32,0)==0;BCryptDestroyHash(h);}BCryptCloseAlgorithmProvider(a,0);}return ok?r:"";}
// RS256 with a key of the published list
static bool rsaOk(const string&n,const string&e,const string&body,const string&sig){string d=sha(body);if(d.empty()||n.size()<256||n.size()>1024||e.empty()||e.size()>8||sig.size()!=n.size())return false;BCRYPT_RSAKEY_BLOB h{BCRYPT_RSAPUBLIC_MAGIC,(ULONG)n.size()*8,(ULONG)e.size(),(ULONG)n.size(),0,0};string b((char*)&h,sizeof h);b+=e+n;BCRYPT_ALG_HANDLE a=0;BCRYPT_KEY_HANDLE k=0;bool ok=false;if(BCryptOpenAlgorithmProvider(&a,BCRYPT_RSA_ALGORITHM,0,0)==0){if(BCryptImportKeyPair(a,0,BCRYPT_RSAPUBLIC_BLOB,&k,(PUCHAR)&b[0],(ULONG)b.size(),0)==0){BCRYPT_PKCS1_PADDING_INFO p{BCRYPT_SHA256_ALGORITHM};ok=BCryptVerifySignature(k,&p,(PUCHAR)&d[0],32,(PUCHAR)&sig[0],(ULONG)sig.size(),BCRYPT_PAD_PKCS1)==0;BCryptDestroyKey(k);}BCryptCloseAlgorithmProvider(a,0);}return ok;}
// who signed in, only when the note is really from OpenAI, for this app, for this very attempt, and still valid
static bool whoIs(const string&tok,const string&cid,const string&nonce,Rq&q,json&c){size_t i=tok.find('.'),j=i==string::npos?i:tok.find('.',i+1);if(j==string::npos)return false;json h=json::parse(un64u(tok.substr(0,i)),nullptr,false);c=json::parse(un64u(tok.substr(i+1,j-i-1)),nullptr,false);if(!h.is_object()||!c.is_object()||S(h,"alg")!="RS256")return false;json ks;if(ask(H_AUTH,L"GET","/.well-known/jwks.json",L"","",ks,q)!=200||!ks.contains("keys")||!ks["keys"].is_array())return false;
 bool ok=false;for(auto&k:ks["keys"])if(S(k,"kid")==S(h,"kid")&&S(k,"kty")=="RSA")ok|=rsaOk(un64u(S(k,"n")),un64u(S(k,"e")),tok.substr(0,j),un64u(tok.substr(j+1)));if(!ok||S(c,"iss")!="https://auth.openai.com"||S(c,"nonce")!=nonce||S(c,"sub").empty()||N(c,"exp",0)*1000<unixNow())return false;
 auto a=c.find("aud");if(a==c.end())return false;if(a->is_string())return a->get<string>()==cid;if(a->is_array())for(auto&x:*a)if(x.is_string()&&x.get<string>()==cid)return true;return false;}
// ---- the sign-in: the browser does it, and comes back to a door that is open on this PC only, for this attempt only
static std::atomic<int> inGen{0};static std::shared_ptr<Rq> inRq;
static string page_(bool ok){const wchar_t*a=ok?L_(L"تمام، ارجع لماس",L"Done. Go back to MAS"):L_(L"ما كمل تسجيل الدخول. ارجع لماس وجرب مرة ثانية",L"The sign-in did not finish. Go back to MAS and try again");return "<!doctype html><html dir="+string(g_en?"ltr":"rtl")+"><meta charset=utf-8><meta name=viewport content=\"width=device-width\"><title>MAS</title><body style=\"margin:0;height:100vh;display:grid;place-items:center;background:#071a3d;color:#fff;font:600 22px 'Segoe UI',system-ui,sans-serif;text-align:center\"><p style=\"padding:24px;max-width:26em;line-height:1.7\">"+U(a)+"</p>";}
static void answer(SOCKET c,const char*st,const string&b){string r="HTTP/1.1 "+string(st)+"\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: "+std::to_string(b.size())+"\r\nReferrer-Policy: no-referrer\r\nCache-Control: no-store\r\nContent-Security-Policy: default-src 'none'; style-src 'unsafe-inline'\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n"+b;size_t o=0;while(o<r.size()){int n=send(c,r.data()+o,(int)(r.size()-o),0);if(n<=0)break;o+=n;}shutdown(c,SD_SEND);}
static std::map<string,string> query(const string&s){std::map<string,string> m;size_t i=0;while(i<s.size()){size_t e=s.find('&',i);if(e==string::npos)e=s.size();string p=s.substr(i,e-i);size_t q=p.find('=');string v=q==string::npos?"":p.substr(q+1),o;for(size_t k=0;k<v.size();k++)if(v[k]=='+')o+=' ';else if(v[k]=='%'&&k+2<v.size()&&isxdigit((BYTE)v[k+1])&&isxdigit((BYTE)v[k+2])){o+=(char)strtol(v.substr(k+1,2).c_str(),0,16);k+=2;}else o+=v[k];m.emplace(p.substr(0,q),o);i=e+1;}return m;}
// waits for the one right visit. Anything else that knocks gets a 404 and changes nothing
static bool comeBack(SOCKET s,int gen,const string&state,std::map<string,string>&out){ULONGLONG end=GetTickCount64()+300000;while(GetTickCount64()<end&&inGen==gen&&!g_ending){fd_set f;FD_ZERO(&f);FD_SET(s,&f);timeval t{0,300000};if(select(0,&f,0,0,&t)<=0)continue;SOCKET c=accept(s,0,0);if(c==INVALID_SOCKET)continue;DWORD w=3000;setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,(char*)&w,sizeof w);setsockopt(c,SOL_SOCKET,SO_SNDTIMEO,(char*)&w,sizeof w);string r;char b[2048];while(r.size()<16384&&r.find("\r\n\r\n")==string::npos){int n=recv(c,b,sizeof b,0);if(n<=0)break;r.append(b,n);}
  size_t a=r.find(' '),z=a==string::npos?a:r.find(' ',a+1);string u=z==string::npos?"":r.substr(a+1,z-a-1);bool got=false;if(r.rfind("GET ",0)==0&&u.rfind("/auth/callback?",0)==0){auto m=query(u.substr(15));if(m["state"]==state){got=true;answer(c,"200 OK",page_(m["code"].size()>0));out=m;}else answer(c,"400 Bad Request",page_(false));}else answer(c,"404 Not Found","");closesocket(c);if(got)return true;}return false;}
static void openUrl(const string&u){
#ifdef MASTEST
 wchar_t f[MAX_PATH];if(GetEnvironmentVariableW(L"MAS_OPEN",f,MAX_PATH)){spit(f,u);return;}
#endif
 ShellExecuteW(0,L"open",W(u).c_str(),0,0,SW_SHOWNORMAL);}
static void revoke(const string&rt,const string&cid,Rq&q,bool&ok){ok=false;json o;for(int i=0;i<2&&!ok;i++){if(i)Sleep(700);int c=ask(H_AUTH,L"POST","/api/accounts/oauth/revoke",FORM,form({{"token",rt},{"token_type_hint","refresh_token"},{"client_id",cid}}),o,q);ok=c==200;if(c>=400&&c<500)break;}}
static string signIn(int gen,Rq&q){WSADATA wd;if(WSAStartup(MAKEWORD(2,2),&wd))return"port";struct Bye{~Bye(){WSACleanup();}}bye;SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(s==INVALID_SOCKET)return"port";struct Cl{SOCKET&s;~Cl(){if(s!=INVALID_SOCKET)closesocket(s);}}cl{s};
 BOOL x=TRUE;setsockopt(s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char*)&x,sizeof x);sockaddr_in a{};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);int port=0;for(int p:{1455,1457,1459,0}){a.sin_port=htons((u_short)p);if(bind(s,(sockaddr*)&a,sizeof a)==0){int n=sizeof a;getsockname(s,(sockaddr*)&a,&n);port=ntohs(a.sin_port);break;}}if(!port||listen(s,4))return"port";
 string host,cid,sub;{Lk g(lk);host=S(sec,"host");cid=S(sec,"cid");sub=S(sec,"sub");if(host.empty()){string r=rnd(16);if(r.empty())return"port";r[6]=(char)((r[6]&15)|64);r[8]=(char)((r[8]&63)|128);char b[64];const BYTE*p=(const BYTE*)r.data();snprintf(b,64,"urn:uuid:%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],p[8],p[9],p[10],p[11],p[12],p[13],p[14],p[15]);sec["host"]=host=b;keepSec();}}
 string state=b64u(rnd(24)),nonce=b64u(rnd(24)),ver=b64u(rnd(48));if(state.size()<30||nonce.size()<30||ver.size()<60)return"port";string back="http://127.0.0.1:"+std::to_string(port)+"/auth/callback",u="https://auth.openai.com/api/accounts/authorize?"+form({{"client_id",cid.empty()?"dynamic_agent_client":cid},{"ext_agent_host_id",host},{"response_type","code"},{"redirect_uri",back},{"scope","openid profile email offline_access resource.invoke chatgpt.tokens.use.direct"},{"resource",RES},{"state",state},{"nonce",nonce},{"code_challenge_method","S256"},{"code_challenge",b64u(sha(ver))}});if(cid.empty())u+="&agent_name_hint=MAS";
 openUrl(u);std::map<string,string> m;if(!comeBack(s,gen,state,m))return inGen==gen?"time":"";closesocket(s);s=INVALID_SOCKET;if(m["code"].empty())return m["error"]=="access_denied"?"deny":"no";string c2=m["client_id"];if(cid.empty()){if(c2.empty()||c2.size()>200)return"no";cid=c2;}else if(c2.size()&&c2!=cid)return"no";say("in","");
 json o,who;int c=ask(H_AUTH,L"POST","/api/accounts/oauth/token",FORM,form({{"grant_type","authorization_code"},{"client_id",cid},{"code",m["code"]},{"code_verifier",ver},{"redirect_uri",back},{"resource",RES}}),o,q);if(c!=200){if(c==400){Lk g(lk);sec.erase("cid");sec.erase("sub");keepSec();}return c?"no":"net";}
 string at=S(o,"access_token"),rt=S(o,"refresh_token"),sc=" "+S(o,"scope")+" ";bool ok=false;auto undo=[&]{if(rt.size())revoke(rt,cid,q,ok);};if(at.empty()||rt.empty()||!whoIs(S(o,"id_token"),cid,nonce,q,who)){undo();return"no";}
 if(sub.size()&&S(who,"sub")!=sub){undo();Lk g(lk);sec.erase("cid");sec.erase("sub");keepSec();return"other";} /* another person's account: it gets a registration of its own the next time */if(sc.find(" chatgpt.tokens.use.direct ")==string::npos){undo();return"plan";}if(inGen!=gen){undo();return"";}
 Lk g(lk);sec["cid"]=cid;sec["sub"]=S(who,"sub");sec["gpt"]={{"email",S(who,"email")},{"at",at},{"rt",rt},{"exp",unixNow()+N(o,"expires_in",3600)*1000}};models_.erase("gpt");keepSec();return"ok";}
static void getModels(const string&p);
static DWORD WINAPI inRun(void*v){int gen=(int)(INT_PTR)v;std::shared_ptr<Rq> q;{Lk g(lk);q=inRq;}string r=signIn(gen,*q);if(inGen!=gen)return 0;if(r=="ok"){say("","");getModels("gpt");toPage({{"op","_ai"},{"k","in"}});HWND d=FindWindowW(DASH_CLASS,0);if(d&&IsWindowVisible(d))PostMessageW(d,WM_FRONT,0,0);}else say("",r);return 0;}
// a key that is good for a while. again: the one we have was refused. "": fine, or why not: auth (sign in again), net
static string fresh(bool again,string&at,const string&was){Lk one(rlk);string rt,cid;{Lk g(lk);const json&q=O(sec,"gpt");rt=S(q,"rt");at=S(q,"at");cid=S(sec,"cid");if(rt.empty())return"auth";if(!(again&&at==was)&&N(q,"exp",0)-unixNow()>120000)return"";}
 Rq q;json o;int c=ask(H_AUTH,L"POST","/api/accounts/oauth/token",FORM,form({{"grant_type","refresh_token"},{"client_id",cid},{"refresh_token",rt},{"resource",RES}}),o,q);Lk g(lk);if(c==200&&S(o,"access_token").size()){at=S(o,"access_token");auto i=sec.find("gpt");if(i==sec.end())return"auth";(*i)["at"]=at;if(S(o,"refresh_token").size())(*i)["rt"]=S(o,"refresh_token");(*i)["exp"]=unixNow()+N(o,"expires_in",3600)*1000;keepSec();return"";}
 string e=S(o,"error");if(e.empty())e=S(O(o,"error"),"code");if(c==401||(c==400&&(e=="invalid_grant"||e=="invalid_refresh_token"||e.find("token_")!=string::npos))){sec.erase("gpt");models_.erase("gpt");err_="again";keepSec();return"auth";}return"net";}
static DWORD WINAPI outRun(void*){string rt,cid;bool ok=true;{Lk one(rlk);{Lk g(lk);rt=S(O(sec,"gpt"),"rt");cid=S(sec,"cid");sec.erase("gpt");models_.erase("gpt");busy_="out";err_.clear();keepSec();}}tell(); // gone from this PC first; a refresh that was on its way has ended by now, so this is the newest one
 if(rt.size()){Rq q;revoke(rt,cid,q,ok);}say("",ok?"":"unsure");return 0;}
static string mask(string s){vector<string> k;{Lk g(lk);for(auto x:{S(O(sec,"gpt"),"at"),S(O(sec,"gpt"),"rt"),S(O(sec,"claude"),"key")})if(x.size()>7)k.push_back(x);}for(auto&x:k)for(size_t i;(i=s.find(x))!=string::npos;)s.replace(i,x.size(),"***");return s;}
static wstring headOf(const string&p,const string&key){return p=="gpt"?L"Authorization: Bearer "+W(key)+L"\r\nContent-Type: application/json\r\n":L"x-api-key: "+W(key)+L"\r\nanthropic-version: 2023-06-01\r\nContent-Type: application/json\r\n";}
static string keyOf(const string&p,bool again,string&key){string was=key;if(p=="gpt")return fresh(again,key,was);Lk g(lk);key=S(O(sec,"claude"),"key");return key.empty()?"none":"";}
static void getModels(const string&p){string key;json o;int c=0;for(int t=0;t<2;t++){if(keyOf(p,t>0,key).size())return;Rq q;c=ask(p=="gpt"?H_OAI:H_ANT,L"GET",p=="gpt"?"/v1/models":"/v1/models?limit=100",headOf(p,key),"",o,q);if(c!=401||p!="gpt")break;}if(c!=200)return;{Lk g(lk);json l=json::array();for(auto k:{"models","data"})if(o.contains(k)&&o[k].is_array()){for(auto&x:o[k])if(x.is_object())l.push_back({{"id",S(x,"slug",S(x,"id").c_str())},{"display_name",S(x,"display_name")},{"visibility",S(x,"visibility","list")}});break;}models_[p]=l;}tell();}
static DWORD WINAPI modRun(void*v){string*p=(string*)v;getModels(*p);delete p;tell();return 0;}
// what is attached: base64 in pieces from the page, kept in memory for one question, and put where its mark stands in the request
static std::map<string,string> files_;static bool fileId(const string&s){if(s.empty()||s.size()>40)return false;for(char c:s)if(!isalnum((BYTE)c))return false;return true;}
static void filesOff(){Lk g(lk);files_.clear();}
static bool fill(string&b,const json&ids){if(!ids.is_array())return true;Lk g(lk);for(auto&x:ids){if(!x.is_string())continue;string i=x.get<string>(),m="@@MASF:"+i+"@@";auto f=files_.find(i);size_t k=b.find(m);if(k==string::npos)continue;if(f==files_.end())return false;b.replace(k,m.size(),f->second);}return true;}
// ---- a question. What comes is passed on whole lines at a time; nothing that is secret is ever in it
struct Run{string id,p,b;std::shared_ptr<Rq> q=std::make_shared<Rq>();};static std::shared_ptr<Run> cur;
static DWORD WINAPI askRun(void*v){std::shared_ptr<Run> r=*(std::shared_ptr<Run>*)v;delete(std::shared_ptr<Run>*)v;string key,e,buf,bad;int code=0;ULONGLONG last=0;bool lost=false;toPage({{"op","_ai"},{"k","g"},{"id",r->id}});
 for(int t=0;t<2;t++){e=keyOf(r->p,t>0,key);if(e.size())break;bad.clear();buf.clear();bool got=false;ULONGLONG t0=GetTickCount64();auto one=[&]{return call(r->p=="gpt"?H_OAI:H_ANT,L"POST",r->p=="gpt"?"/v1/responses":"/v1/messages",headOf(r->p,key),r->b,[&](const char*p,size_t n){buf.append(p,n);got=true; // an error is one small text, a good answer a stream
    size_t i=buf.rfind('\n');if(i==string::npos)return buf.size()<4000000;string s=buf.substr(0,i+1);buf.erase(0,i+1);if(s.find("data:")==string::npos&&s.find("event:")==string::npos&&s.find_first_not_of("\r\n")!=string::npos){bad+=s;return bad.size()<64000;}
    if(!toPage({{"op","_ai"},{"k","d"},{"id",r->id},{"x",mask(s)}})){lost=true;return false;}ULONGLONG w=GetTickCount64();if(w-last<25)Sleep((DWORD)(25-(w-last)));last=GetTickCount64();return !r->q->off;},*r->q);};code=one();if(!code&&!got&&!r->q->off&&GetTickCount64()-t0<4000)code=one(); // a line kept open from before may have died in the meantime
  if(code==401&&r->p=="gpt"&&!r->q->off)continue;break;}
 bool off=r->q->off||lost;if(lost)filesOff();bad+=buf;if(code<0){if(e.empty())e="net";code=-code;}else if(!code&&e.empty())e="net";if(off)e="stop";{Lk g(lk);if(cur==r)cur.reset();}
 toPage({{"op","_ai"},{"k","e"},{"id",r->id},{"code",code},{"err",e},{"body",code!=200?mask(bad).substr(0,4000):""}});if(e=="auth")tell();return 0;}
/* the conversations: ai-chats.bin is the list (which is open, titles, times), and each one has a file of its own in ai-chats, all of them DPAPI. If the list cannot be read it is made again from the files, so none is ever lost with it */
static wstring chatF(const string&i){wstring d=file(L"ai-chats");CreateDirectoryW(d.c_str(),0);return d+L"\\"+W(i)+L".bin";}
static bool putChat(const wstring&f,const string&s){string e=dpapi(true,s);return e.size()&&spit(f,e);}
static string chatIx(){wstring f=file(L"ai-chats.bin");string s=dpapi(false,slurp(f));json x=json::parse(s,nullptr,false);if(x.is_object()&&x.contains("l")&&x["l"].is_array())return s;json l=json::array();WIN32_FIND_DATAW w;HANDLE g=FindFirstFileW((file(L"ai-chats")+L"\\*.bin").c_str(),&w);if(g==INVALID_HANDLE_VALUE)return"";
 do{string i=U(w.cFileName);i=i.substr(0,i.size()-4);if(!fileId(i))continue;json h=json::parse(dpapi(false,slurp(chatF(i))),nullptr,false);if(!h.is_array()||h.empty())continue;string t;for(auto&m:h)if(m.is_object()&&S(m,"r")=="u"){t=S(m,"x");break;}wstring z=W(t).substr(0,80);for(auto&c:z)if(c<32)c=L' ';ULONGLONG a=((ULONGLONG)w.ftLastWriteTime.dwHighDateTime<<32|w.ftLastWriteTime.dwLowDateTime)/10000-11644473600000ULL;l.push_back({{"i",i},{"t",U(z)},{"a",(double)a}});}while(FindNextFileW(g,&w));FindClose(g);
 if(l.empty())return"";std::sort(l.begin(),l.end(),[](const json&a,const json&b){return N(a,"a",0)>N(b,"a",0);});return dump({{"c",""},{"l",l}});}
static void stopAsk(const string&id){std::shared_ptr<Run> r;{Lk g(lk);r=cur;if(!r||(id.size()&&r->id!=id))return;cur.reset();}r->q->stop();}
// ---- a key for Claude, taken from the clipboard so that it is never typed into the page
static string clip(){string s;if(!OpenClipboard(g_isl))return s;if(HANDLE h=GetClipboardData(CF_UNICODETEXT)){size_t n=GlobalSize(h)/2;if(auto*p=(const wchar_t*)GlobalLock(h)){wstring w(p,wcsnlen(p,min<size_t>(n,4000)));GlobalUnlock(h);s=U(w);}}CloseClipboard();while(s.size()&&(BYTE)s.back()<=32)s.pop_back();while(s.size()&&(BYTE)s[0]<=32)s.erase(0,1);return s;}
static bool keyish(const string&k){if(k.rfind("sk-ant-",0)!=0||k.size()<24||k.size()>300)return false;for(char c:k)if(!isalnum((BYTE)c)&&c!='-'&&c!='_')return false;return true;}
static DWORD WINAPI keyRun(void*v){string*k=(string*)v,key=*k;SecureZeroMemory(&(*k)[0],k->size());delete k;Rq q;json o;int c=ask(H_ANT,L"GET","/v1/models?limit=100",headOf("claude",key),"",o,q);if(c!=200){say("",c==401?"key":c==403?"perm":c?"odd":"net");return 0;}{Lk g(lk);sec["claude"]={{"key",key}};keepSec();}PostMessageW(g_isl,WM_AI,1,0);getModels("claude");say("","");return 0;}
static void go(LPTHREAD_START_ROUTINE f,void*p=0){HANDLE t=CreateThread(0,0,f,p,0,0);if(t)CloseHandle(t);}
void aiDone(void*){if(!keyish(clip()))return;if(OpenClipboard(g_isl)){EmptyClipboard();CloseClipboard();}} // the key was taken in: it does not stay on the clipboard
void aiInit(){if(inited)return;inited=true;string b=slurp(file(L"ai.bin"));if(b.empty())return;json j=json::parse(dpapi(false,b),nullptr,false);Lk g(lk);if(j.is_object()){sec=j;has_=S(O(sec,"gpt"),"rt").size()||S(O(sec,"claude"),"key").size();}}
void aiCmd(const json&j){string a=S(j,"a"),p=S(j,"p");aiInit();if(p!="gpt"&&p!="claude")p="";
 if(a=="hi"){tell();string x=chatIx(),h;if(x.size()){string c=S(json::parse(x,nullptr,false),"c");if(fileId(c))h=dpapi(false,slurp(chatF(c)));}else h=dpapi(false,slurp(file(L"ai-chat.bin")));json q={{"op","_ai"},{"k","hist"},{"h",h},{"ix",x}};aiWaiting(q);toPage(q);return;}
 if(a=="view"){tell();return;}
 if(a=="keep"){string i=S(j,"id"),h=S(j,"h"),x=S(j,"ix");bool ok=true;if(fileId(i)){if(h.empty()||h=="[]")DeleteFileW(chatF(i).c_str());else if(h.size()<3000000)ok=putChat(chatF(i),h);}if(j.contains("no")&&j["no"].is_array())for(auto&k:j["no"])if(k.is_string()&&fileId(k.get<string>()))DeleteFileW(chatF(k.get<string>()).c_str());
  if(x.size()&&x.size()<3000000&&putChat(file(L"ai-chats.bin"),x)&&ok)DeleteFileW(file(L"ai-chat.bin").c_str());return;} // the single conversation of before is let go only when it stands among the others
 if(a=="load"){string i=S(j,"id");toPage({{"op","_ai"},{"k","chat"},{"id",i},{"h",fileId(i)?dpapi(false,slurp(chatF(i))):""}});return;}
 if(a=="in"){if(!trial())return;int g=++inGen;{Lk l(lk);if(inRq)inRq->stop();inRq=std::make_shared<Rq>();}say("open","");go(inRun,(void*)(INT_PTR)g);return;}
 if(a=="instop"){++inGen;{Lk l(lk);if(inRq)inRq->stop();}say("","");return;}
 if(a=="out"){stopAsk("");go(outRun);return;}
 if(a=="key"){string k=clip();if(!keyish(k)){say("","clip");return;}say("key","");go(keyRun,new string(k));return;}
 if(a=="keydel"){{Lk g(lk);if(cur&&cur->p=="claude")cur->q->stop();sec.erase("claude");models_.erase("claude");err_.clear();if(!sec.contains("host")&&!sec.contains("gpt"))sec=json::object();keepSec();}tell();return;}
 if(a=="models"){if(p.size())go(modRun,new string(p));return;}
 if(a=="file"){string i=S(j,"id"),x=S(j,"x");size_t o=(size_t)N(j,"o",0),n=(size_t)N(j,"n",0),z=0;if(!fileId(i)||!n||n>16000000)return;for(char c:x)if(!isalnum((BYTE)c)&&c!='+'&&c!='/'&&c!='=')return;{Lk g(lk);if(!o)files_[i].clear();string&f=files_[i];if(f.size()!=o||o+x.size()>n)return;if(!o)f.reserve(n);f+=x;z=f.size();}if(z==n)toPage({{"op","_ai"},{"k","f"},{"id",i}});return;}
 if(a=="filedrop"){filesOff();return;}
 if(a=="stop"){stopAsk(S(j,"id"));return;}
 if(a=="ask"){static string lastId;if(S(j,"id")==lastId){toPage({{"op","_ai"},{"k","g"},{"id",lastId}});return;}lastId=S(j,"id"); /* asked again only because the first word that it came was lost */auto r=std::make_shared<Run>();r->id=S(j,"id");r->p=p;r->b=j.contains("b")?dump(j["b"]):"{}";if(p.empty())return;if(j.contains("f")&&!fill(r->b,j["f"])){toPage({{"op","_ai"},{"k","e"},{"id",r->id},{"code",0},{"err","net"},{"body",""}});return;}std::shared_ptr<Run> o;{Lk g(lk);o=cur;cur=r;}if(o)o->q->stop();go(askRun,new std::shared_ptr<Run>(r));return;}
 if(a=="sh"){aiNotch(j);return;}}
void aiTick(){}
