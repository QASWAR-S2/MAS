// Shared projects: device keys, encryption and syncing with the mailbox (see mail/src.js).
// Everything about MAS data happens on the notch's own thread; a short-lived worker thread only does network and AES for one job at a time.
// Nothing here runs, and no connection is made, until the user shares a project or opens an invite.
#include "common.h"
#include "share.h"
#include "cal.h"
#include <functional>
#include <atomic>
#include <bcrypt.h>
#include <winhttp.h>
#include <wincrypt.h>
#include <deque>
#include <cstdio>
#include <set>
#include <map>
#ifndef MAS_HOST
#define MAS_HOST L"masapp.online"
#endif
#define MAS_HOST_OLD L"mas.qaswar.workers.dev" // the same mailbox under its first address: 2.0 and 2.1 know only this one, and it stays if the other is ever given up
typedef std::string Bin;
// ---- small crypto layer over Windows CNG
static string b64(const Bin&b){static const char*A="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";string r;size_t i=0,n=b.size();auto u=[&](size_t k){return(unsigned)(BYTE)b[k];};for(;i+2<n;i+=3){unsigned v=u(i)<<16|u(i+1)<<8|u(i+2);r+=A[v>>18];r+=A[v>>12&63];r+=A[v>>6&63];r+=A[v&63];}if(n-i==1){unsigned v=u(i)<<16;r+=A[v>>18];r+=A[v>>12&63];}else if(n-i==2){unsigned v=u(i)<<16|u(i+1)<<8;r+=A[v>>18];r+=A[v>>12&63];r+=A[v>>6&63];}return r;}
static Bin un64(const string&s){Bin r;unsigned v=0;int k=0;for(char c:s){int d=c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a'+26:c>='0'&&c<='9'?c-'0'+52:c=='-'||c=='+'?62:c=='_'||c=='/'?63:-1;if(d<0)return"";v=v<<6|d;if(++k==4){r+=(char)(v>>16);r+=(char)(v>>8);r+=(char)v;v=0;k=0;}}if(k==2)r+=(char)(v>>4);else if(k==3){r+=(char)(v>>10);r+=(char)(v>>2);}return r;}
static string hx(const Bin&b){static const char*H="0123456789abcdef";string r;for(BYTE c:b){r+=H[c>>4];r+=H[c&15];}return r;}
static string str(int v){return std::to_string(v);}
static Bin rnd(int n){Bin b(n,0);if(BCryptGenRandom(0,(PUCHAR)&b[0],n,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)return"";return b;}
static BCRYPT_ALG_HANDLE alg(int i){static BCRYPT_ALG_HANDLE a[4];static const wchar_t*N[]={BCRYPT_SHA256_ALGORITHM,BCRYPT_AES_ALGORITHM,BCRYPT_ECDSA_P256_ALGORITHM,BCRYPT_ECDH_P256_ALGORITHM};static CRITICAL_SECTION*cs=[]{auto*c=new CRITICAL_SECTION;InitializeCriticalSection(c);return c;}();EnterCriticalSection(cs);if(!a[i]&&BCryptOpenAlgorithmProvider(&a[i],N[i],0,0)==0&&i==1)BCryptSetProperty(a[i],BCRYPT_CHAINING_MODE,(PUCHAR)BCRYPT_CHAIN_MODE_GCM,sizeof BCRYPT_CHAIN_MODE_GCM,0);LeaveCriticalSection(cs);return a[i];}
static Bin sha(const Bin&d){Bin r(32,0);BCRYPT_HASH_HANDLE h=0;if(BCryptCreateHash(alg(0),&h,0,0,0,0,0)!=0)return"";BCryptHashData(h,(PUCHAR)d.data(),(ULONG)d.size(),0);BCryptFinishHash(h,(PUCHAR)&r[0],32,0);BCryptDestroyHash(h);return r;}
static bool gcm(bool enc,const Bin&key,const Bin&iv,const string&aad,const Bin&in,Bin&out){ // sealed form: 12 bytes iv, text, 16 bytes tag
 if(key.size()!=32||(!enc&&in.size()<16))return false;BCRYPT_KEY_HANDLE k=0;if(BCryptGenerateSymmetricKey(alg(1),&k,0,0,(PUCHAR)key.data(),32,0)!=0)return false;BYTE tag[16];ULONG n=(ULONG)(enc?in.size():in.size()-16),got=0;if(!enc)memcpy(tag,in.data()+n,16);BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO m;BCRYPT_INIT_AUTH_MODE_INFO(m);m.pbNonce=(PUCHAR)iv.data();m.cbNonce=12;m.pbAuthData=(PUCHAR)aad.data();m.cbAuthData=(ULONG)aad.size();m.pbTag=tag;m.cbTag=16;out.assign(n+1,0);
 NTSTATUS s=enc?BCryptEncrypt(k,(PUCHAR)in.data(),n,&m,0,0,(PUCHAR)&out[0],n,&got,0):BCryptDecrypt(k,(PUCHAR)in.data(),n,&m,0,0,(PUCHAR)&out[0],n,&got,0);BCryptDestroyKey(k);if(s!=0){out.clear();return false;}out.resize(n);if(enc)out.append((char*)tag,16);return true;}
static string seal(const Bin&key,const string&aad,const Bin&t){Bin iv=rnd(12),o;return iv.size()==12&&gcm(true,key,iv,aad,t,o)?b64(iv+o):"";}
static bool openS(const Bin&key,const string&aad,const string&s,Bin&o){Bin b=un64(s);return b.size()>=28&&gcm(false,key,b.substr(0,12),aad,b.substr(12),o);}
struct Keys{Bin sig,dh;string pub,dpub,id;};static Keys me,mw; // me: this device. mw: the person it speaks for in shared projects; the same one until devices are linked (dev.hpp). Private blobs (X,Y,d) and public names
static thread_local const Keys*asK=0;static const Keys&ky(){return asK?*asK:me;}
static Bin genKey(int a){BCRYPT_KEY_HANDLE k=0;if(BCryptGenerateKeyPair(alg(a),&k,256,0)!=0)return"";BYTE b[200];ULONG n=0;bool ok=BCryptFinalizeKeyPair(k,0)==0&&BCryptExportKey(k,0,BCRYPT_ECCPRIVATE_BLOB,b,200,&n,0)==0&&n==104;BCryptDestroyKey(k);return ok?Bin((char*)b+8,96):Bin();}
static BCRYPT_KEY_HANDLE impKey(int a,bool priv,const Bin&x){ULONG h[2]={(ULONG)(a==2?(priv?BCRYPT_ECDSA_PRIVATE_P256_MAGIC:BCRYPT_ECDSA_PUBLIC_P256_MAGIC):(priv?BCRYPT_ECDH_PRIVATE_P256_MAGIC:BCRYPT_ECDH_PUBLIC_P256_MAGIC)),32};Bin b((char*)h,8);b+=x;BCRYPT_KEY_HANDLE k=0;return x.size()==(priv?96u:64u)&&BCryptImportKeyPair(alg(a),0,priv?BCRYPT_ECCPRIVATE_BLOB:BCRYPT_ECCPUBLIC_BLOB,&k,(PUCHAR)b.data(),(ULONG)b.size(),0)==0?k:0;}
static Bin sign(const Bin&d){BCRYPT_KEY_HANDLE k=impKey(2,true,ky().sig);if(!k)return"";Bin h=sha(d),r(64,0);ULONG n=0;bool ok=BCryptSignHash(k,0,(PUCHAR)&h[0],32,(PUCHAR)&r[0],64,&n,0)==0&&n==64;BCryptDestroyKey(k);return ok?r:Bin();}
static Bin agreeK(const Bin&dh,const string&peer){Bin r;BCRYPT_KEY_HANDLE a=impKey(3,true,dh),b=impKey(3,false,un64(peer));BCRYPT_SECRET_HANDLE s=0;if(a&&b&&BCryptSecretAgreement(a,b,&s,0)==0){BCryptBuffer q{sizeof(BCRYPT_SHA256_ALGORITHM),KDF_HASH_ALGORITHM,(PVOID)BCRYPT_SHA256_ALGORITHM};BCryptBufferDesc d{BCRYPTBUFFER_VERSION,1,&q};BYTE o[32];ULONG n=0;if(BCryptDeriveKey(s,BCRYPT_KDF_HASH,&d,o,32,&n,0)==0&&n==32)r.assign((char*)o,32);BCryptDestroySecret(s);}if(a)BCryptDestroyKey(a);if(b)BCryptDestroyKey(b);return r;}
static Bin agree(const string&peer){return agreeK(ky().dh,peer);}
static string idOf(const string&pub,const string&dh){return hx(sha(pub+"."+dh)).substr(0,32);}
static string wrapFor(const string&dh,const string&box,int e,const Bin&K){Bin z=agree(dh);return z.empty()?"":ky().dpub+"."+seal(sha("mas-wrap"+z),box+"|"+std::to_string(e),K);}
static Bin unwrapK(const Bin&dh,const string&w,const string&box,int e){size_t p=w.find('.');Bin K;if(p==string::npos)return"";Bin z=agreeK(dh,w.substr(0,p));if(z.empty()||!openS(sha("mas-wrap"+z),box+"|"+std::to_string(e),w.substr(p+1),K)||K.size()!=32)return"";return K;}
static Bin unwrap(const string&w,const string&box,int e){return unwrapK(mw.dh,w,box,e);}static Bin unwrapD(const string&w,const string&box,int e){return unwrapK(ky().dh,w,box,e);} // a project's key is for the person, the devices' key for one device
Bin dpapi(bool on,const Bin&d){DATA_BLOB i{(DWORD)d.size(),(BYTE*)d.data()},o{};Bin r;if(on?CryptProtectData(&i,L"MAS",0,0,0,CRYPTPROTECT_UI_FORBIDDEN,&o):CryptUnprotectData(&i,0,0,0,0,CRYPTPROTECT_UI_FORBIDDEN,&o)){r.assign((char*)o.pbData,o.cbData);LocalFree(o.pbData);}return r;}
// ---- network (worker thread)
static LONGLONG unixMs(){FILETIME f;GetSystemTimeAsFileTime(&f);return(LONGLONG)(((ULONGLONG)f.dwHighDateTime<<32|f.dwLowDateTime)/10000)-11644473600000LL;}
static LONGLONG clockOff=0;static LONGLONG nowMs(){return unixMs()+clockOff;}
/* Two addresses, one mailbox: what is signed holds the path and never the host, so a device is the same one on both. The new one is used; when it cannot be reached, or what answers there is not the mailbox, the old one is asked,
   and if that one answers it is used for an hour before the new one gets another try. With no net at all neither answers and nothing changes */
static std::atomic<ULONGLONG> oldT{0};
static string hostOf(bool old){
#ifdef MASTEST
 char b[100];DWORD n=GetEnvironmentVariableA(old?"MAS_HOST2":"MAS_HOST",b,100);if(n&&n<100)return b;if(old&&GetEnvironmentVariableA("MAS_HOST",b,100))return""; // host:port, plain http, only in test builds
#endif
 return U(old?MAS_HOST_OLD:MAS_HOST);}
static bool useOld(){ULONGLONG t=oldT;return t&&GetTickCount64()<t;}
static string hostUrl(){return hostOf(useOld());}

static HINTERNET session(){static HINTERNET ses=[]{HINTERNET s=WinHttpOpen(L"MAS/2",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,0,0,0);if(!s)s=WinHttpOpen(L"MAS/2",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,0,0,0);if(s)WinHttpSetTimeouts(s,8000,8000,15000,20000);return s;}();return ses;}
void*webSession(){return session();}
// one encrypted piece of a file, up (b) or down (t)
static volatile LONG fStop=0; // the one being fetched is not wanted any more
static int piece1(const string&h,const string&path,const Bin*b,Bin&t){HINTERNET ses=session();t.clear();if(!ses)return 0;int port=443;bool tls=true;string hn=h;size_t c=h.find(':');if(c!=string::npos){port=atoi(h.c_str()+c+1);hn=h.substr(0,c);tls=false;}HINTERNET k=WinHttpConnect(ses,W(hn).c_str(),(INTERNET_PORT)port,0);if(!k)return 0;HINTERNET r=WinHttpOpenRequest(k,b?L"POST":L"GET",W(path).c_str(),0,0,0,tls?WINHTTP_FLAG_SECURE:0);int code=0;
 if(r){WinHttpSetTimeouts(r,8000,8000,180000,60000);DWORD red=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;WinHttpSetOption(r,WINHTTP_OPTION_REDIRECT_POLICY,&red,sizeof red);string hs=hx(sha(b?*b:Bin())),ts=std::to_string(nowMs()),sg=b64(sign(string(b?"POST":"GET")+"\n"+path+"\n"+ts+"\n"+hs));wstring hd=L"Content-Type: application/octet-stream\r\nX-MAS: "+W(ky().pub+"."+ky().dpub+"."+ts+"."+sg)+L"\r\n";if(b)hd+=L"X-MAS-H: "+W(hs)+L"\r\n";
  if(WinHttpSendRequest(r,hd.c_str(),(DWORD)-1,b?(LPVOID)b->data():0,b?(DWORD)b->size():0,b?(DWORD)b->size():0,0)&&WinHttpReceiveResponse(r,0)){DWORD v=0,z=4;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&v,&z,0);code=(int)v;DWORD n=0;if(!b&&v==200)t.reserve(4100000);while(WinHttpQueryDataAvailable(r,&n)&&n){size_t o=t.size();if(o+n>4200000||(!b&&fStop)){code=0;break;}t.resize(o+n);DWORD g=0;if(!WinHttpReadData(r,&t[o],n,&g)){code=0;break;}t.resize(o+g);}}WinHttpCloseHandle(r);}
 WinHttpCloseHandle(k);return code;}
static int piece(const string&path,const Bin*b,Bin&t){bool o=useOld();int c=piece1(hostOf(o),path,b,t);if(c||o)return c;string h=hostOf(true);return h.empty()?0:piece1(h,path,b,t);}
// ours: the answer is the mailbox's own, which always tells the time. A page of whoever holds the address now does not
static int http1(const string&h,const string&path,const json*body,json&out,bool open,bool&ours){HINTERNET ses=session();ours=false;if(!ses)return 0;
 string b=body?body->dump(-1,' ',false,json::error_handler_t::replace):"";out=json::object();
 for(int turn=0;turn<2;turn++){int port=443;bool tls=true;string hn=h;size_t c=h.find(':');if(c!=string::npos){port=atoi(h.c_str()+c+1);hn=h.substr(0,c);tls=false;}
  HINTERNET k=WinHttpConnect(ses,W(hn).c_str(),(INTERNET_PORT)port,0);if(!k)return 0;HINTERNET r=WinHttpOpenRequest(k,body?L"POST":L"GET",W(path).c_str(),0,0,0,tls?WINHTTP_FLAG_SECURE:0);int code=0;string t;
  if(r){DWORD red=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;WinHttpSetOption(r,WINHTTP_OPTION_REDIRECT_POLICY,&red,sizeof red);wstring hd=L"Content-Type: application/json\r\n";if(!open){string ts=std::to_string(nowMs()),sg=b64(sign(string(body?"POST":"GET")+"\n"+path+"\n"+ts+"\n"+hx(sha(b))));hd+=L"X-MAS: "+W(ky().pub+"."+ky().dpub+"."+ts+"."+sg)+L"\r\n";}
   if(WinHttpSendRequest(r,hd.c_str(),(DWORD)-1,(LPVOID)b.data(),(DWORD)b.size(),(DWORD)b.size(),0)&&WinHttpReceiveResponse(r,0)){DWORD v=0,z=4;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&v,&z,0);code=(int)v;DWORD n=0;while(WinHttpQueryDataAvailable(r,&n)&&n){size_t o=t.size();if(o+n>24000000){code=0;break;}t.resize(o+n);DWORD g=0;if(!WinHttpReadData(r,&t[o],n,&g)){code=0;break;}t.resize(o+g);}}WinHttpCloseHandle(r);}
  WinHttpCloseHandle(k);if(!code)return 0;out=json::parse(t,nullptr,false);if(!out.is_object()){out=json::object();return code==200?0:code;} // a sign-in page of a public network answers 200 with a web page
  double sv=N(out,"now",0);if(sv>1.6e12){ours=true;LONGLONG d=(LONGLONG)sv-unixMs();if(llabs(d-clockOff)>1500)clockOff=d;}
  if(code==401&&S(out,"err")=="clock"&&!turn)continue;return code;}
 return 0;}
static int http(const string&path,const json*body,json&out,bool open=false){bool old=useOld(),ours=false;int c=http1(hostOf(old),path,body,out,open,ours);if(old&&!ours)oldT=0;if(ours||old)return c;string h=hostOf(true);if(h.empty())return c;json o2;bool y=false;int d=http1(h,path,body,o2,open,y);if(!y)return c;oldT=GetTickCount64()+3600000;out=o2;return d;}
// ---- files (their own worker thread, so a big file never holds the tasks back)
static const DWORD FPC=4000000;static volatile LONG fAt=0;
static json fileJob(const json&j){string k=S(j,"k"),id=S(j,"id"),p=B(j,"own",false)?string("/me/file"):"/box/"+S(j,"box")+"/file";json r={{"k",k},{"id",id},{"box",S(j,"box")},{"own",B(j,"own",false)}},o,q;Bin K=un64(S(j,"key")),x,c;fAt=0;auto op=[&](json b){r["code"]=http(p,&b,o);r["err"]=S(o,"err");return r["code"]==200;};
 if(k=="fup"){HANDLE h=CreateFileW(W(S(j,"path")).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,0,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,0);if(h==INVALID_HANDLE_VALUE){r["code"]=200;r["err"]="read";return r;}DWORD z=GetFileSize(h,0),n=max(1ul,(z+FPC-1)/FPC),g=0;
  if(op({{"op","new"},{"id",id},{"n",n},{"z",z}})&&!B(o,"have",false)){bool ok=true;for(DWORD i=0;i<n&&ok;i++){x.assign(min(FPC,z-i*FPC),0);if(x.size()&&(!ReadFile(h,&x[0],(DWORD)x.size(),&g,0)||g!=x.size())){r["code"]=200;r["err"]="read";ok=false;break;}Bin iv=rnd(12);if(iv.size()!=12||!gcm(true,K,iv,id+"|"+str(i)+"|"+str(n),x,c)){ok=false;r["code"]=0;break;}c.insert(0,iv);x.clear();x.shrink_to_fit();Bin t;int v=piece(p+"/"+id+"/"+str(i),&c,t);r["code"]=v;if(v!=200){ok=false;json e=json::parse(t,nullptr,false);r["err"]=S(e,"err");}fAt=(LONG)((i+1)*100/n);}if(ok)op({{"op","done"},{"id",id}});}
  else if(B(o,"have",false))r["have"]=true;CloseHandle(h);return r;}
 if(k=="fdn"){int n=(int)N(j,"n",1);wstring f=filePath(id,S(j,"name")),d=f.substr(0,f.find_last_of(L'\\')),t=d+L"\\.part";CreateDirectoryW(d.c_str(),0);HANDLE h=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(h==INVALID_HANDLE_VALUE){r["code"]=200;r["err"]="disk";return r;}bool ok=true;
  for(int i=0;i<n&&ok;i++){int v=fStop?0:piece(p+"/"+id+"/"+str(i),0,c);r["code"]=v;if(fStop){ok=false;r["err"]="stop";break;}if(v!=200){ok=false;json e=json::parse(c,nullptr,false);r["err"]=S(e,"err");break;}DWORD w=0;if(c.size()<28||!gcm(false,K,c.substr(0,12),id+"|"+str(i)+"|"+str(n),c.substr(12),x)){ok=false;r["err"]="bad";}else if(x.size()&&(!WriteFile(h,x.data(),(DWORD)x.size(),&w,0)||w!=x.size())){ok=false;r["err"]="disk";}fAt=(i+1)*100/n;}
  CloseHandle(h);if(ok){ // Windows then treats it like any file that came from the internet, and warns before a program in it is run
   HANDLE z=CreateFileW((t+L":Zone.Identifier").c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(z!=INVALID_HANDLE_VALUE){static const char Z[]="[ZoneTransfer]\r\nZoneId=3\r\n";DWORD w;WriteFile(z,Z,sizeof Z-1,&w,0);CloseHandle(z);}if(!MoveFileExW(t.c_str(),f.c_str(),MOVEFILE_REPLACE_EXISTING)){ok=false;r["err"]="disk";}else SetFileAttributesW(f.c_str(),FILE_ATTRIBUTE_READONLY);}
  if(!ok){DeleteFileW(t.c_str());return r;}r["here"]=true;op({{"op","got"},{"id",id}});return r;}
 if(k=="fgot")op({{"op","got"},{"id",id}});else if(k=="fdel")op({{"op","del"},{"id",id}});else if(k=="fwant")op({{"op","want"},{"ids",json::array({id})}});return r;}
static bool has(const json&o,const char*k){auto i=o.find(k);return i!=o.end()&&!i->is_null();}
static string itemKey(const Bin&K1,const string&t,const string&id){return hx(sha("mas-item"+K1+t+":"+id)).substr(0,32);}
static json pullG(const json&g);static json pushG(const json&j);static json recJob(const json&j);
static json runJob(const json&j){string k=S(j,"k");json r={{"k",k}};if(k=="gpull"){r["g"]=pullG(j["g"]);r["g"]["full"]=N(j["g"],"cur",0)==0;r["code"]=r["g"]["code"];return r;}if(k=="gpush")return pushG(j);if(k=="grec")return recJob(j);
 if(k=="sync"){json q={{"b",json::array()},{"j",j["j"]}},o;if(j.contains("g"))q["g"]=1;for(auto&b:j["b"])q["b"].push_back({{"id",b["id"]}});int c=http("/poll",&q,o);r["code"]=c;r["err"]=S(o,"err");if(c!=200||!o.contains("b"))return r;if(j.contains("g")){if(!has(o,"g"))r["g"]={{"code",403},{"err","none"}};else if(N(o["g"],"s",0)>N(j["g"],"cur",0)||N(o["g"],"a",0)!=N(j["g"],"a",0)||N(j["g"],"cur",0)==0){r["g"]=pullG(j["g"]);r["g"]["full"]=N(j["g"],"cur",0)==0;}else r["g"]={{"same",true}};}r["j"]=o["j"];r["b"]=json::array();
  for(auto&s:o["b"])for(auto&b:j["b"])if(S(b,"id")==S(s,"id")){string id=S(b,"id");json x={{"id",id}};if(s.contains("out")){x["out"]=true;r["b"].push_back(x);continue;}x["role"]=S(s,"role");double cur=N(b,"cur",0);
    if(N(s,"s",0)<=cur&&N(s,"a",0)==N(b,"a",0)&&N(s,"r",0)==N(b,"r",0)&&!B(b,"all",false))continue;
    std::map<int,Bin> K;for(auto&e:O(b,"K").items())K[atoi(e.key().c_str())]=un64(e.value().get<string>());x["i"]=json::array();x["K"]=json::object();bool bad=false;
    for(int g=0;g<400;g++){json p;int c2=http("/box/"+id+"?s="+std::to_string((LONGLONG)cur),0,p);if(c2==403){x["out"]=true;break;}if(c2!=200||!p.contains("i")){bad=true;break;}
     for(auto&w:p["w"]){int e=(int)N(w,"e",0);if(!K.count(e)){Bin z=unwrap(S(w,"w"),id,e);if(z.size()){K[e]=z;x["K"][std::to_string(e)]=b64(z);}}}
     for(auto&i:p["i"]){cur=max(cur,N(i,"v",0));int e=(int)N(i,"e",0);Bin t;if(!K.count(e)||!openS(K[e],id+"|"+S(i,"k")+"|"+std::to_string(e),S(i,"d"),t))continue;json f=json::parse(t,nullptr,false);if(!f.is_object()||!K.count(1)||S(i,"k")!=itemKey(K[1],S(f,"t"),S(f,"id")))continue;x["i"].push_back({{"v",i["v"]},{"by",S(i,"by")},{"t",S(f,"t")},{"id",S(f,"id")},{"f",O(f,"f")}});}
     x["m"]=p["m"];x["a"]=p["a"];x["e"]=p["e"];x["r"]=s["r"];if(p.contains("f"))x["f"]=p["f"];x["v"]=json::array();for(auto&v:p["v"]){Bin z;if(!K.count(1)||!openS(K[1],id+"|inv|"+S(v,"id"),S(v,"x"),z)||z.size()!=16)continue;json w={{"id",S(v,"id")},{"exp",v["exp"]},{"S",b64(z)}};Bin t;if(N(v,"st",0)==1&&idOf(S(v,"pub"),S(v,"dh"))==S(v,"who")&&openS(sha("mas-join"+z),S(v,"id"),S(v,"d"),t)){json d=json::parse(t,nullptr,false);if(d.is_object()&&S(d,"pub")==S(v,"pub")&&S(d,"dh")==S(v,"dh"))w["rq"]={{"who",S(v,"who")},{"dh",S(v,"dh")},{"n",S(d,"n")},{"c",S(d,"c")},{"at",v["at"]}};}x["v"].push_back(w);}
     if(!B(p,"more",false))break;}
    if(bad){r["code"]=0;return r;}x["cur"]=cur;r["b"].push_back(x);}return r;}
 if(k=="push"){string id=S(j,"box");Bin K=un64(S(j,"K")),K1=un64(S(j,"K1"));int e=(int)N(j,"e",1);json q={{"i",json::array()}},o;for(auto&i:j["i"]){string kk=itemKey(K1,S(i,"t"),S(i,"id"));json p={{"t",i["t"]},{"id",i["id"]},{"f",i["f"]}};json z={{"k",kk},{"v",i["v"]},{"e",e},{"d",seal(K,id+"|"+kk+"|"+std::to_string(e),p.dump(-1,' ',false,json::error_handler_t::replace))}};if(B(i,"m",false))z["m"]=1;q["i"].push_back(z);}r["code"]=http("/box/"+id+"/put",&q,o);r["o"]=o;return r;}
 json o;r["code"]=http(S(j,"path"),j.contains("body")?&j["body"]:0,o,B(j,"open",false));r["o"]=o;return r;}
// ---- state, only touched on the notch's thread. Kept encrypted for this Windows account in sync.bin
static json st;static bool busy=false,want=false,dirtySt=false,loaded=false;static ULONGLONG nextT=0,failN=0,needSync=0,pushAt=0,dirt0=0,pushBad=0;static json job;static std::deque<json> evs;
static json&bx(){return st["box"];}static json un=json::array();
static void stSave(){dirtySt=false;st["un"]=un;Bin e=dpapi(true,st.dump(-1,' ',false,json::error_handler_t::replace));if(e.empty())return;wstring f=dataDir()+L"\\sync.bin",t=f+L".tmp";HANDLE h=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(h==INVALID_HANDLE_VALUE)return;DWORD w=0;bool ok=WriteFile(h,e.data(),(DWORD)e.size(),&w,0)&&w==e.size();FlushFileBuffers(h);CloseHandle(h);if(ok)MoveFileExW(t.c_str(),f.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);}
static void setW();
static void setMe(){me.sig=un64(S(st,"sig"));me.dh=un64(S(st,"dh"));me.pub=b64(me.sig.substr(0,64));me.dpub=b64(me.dh.substr(0,64));me.id=idOf(me.pub,me.dpub);setW();}
static bool grp();static void gView();
static bool ident(){if(me.id.size())return true;Bin a=genKey(2),b=genKey(3);if(a.empty()||b.empty())return false;st["sig"]=b64(a);st["dh"]=b64(b);setMe();stSave();return true;}
static json*boxOf(const string&pid){for(auto&e:bx().items())if(S(e.value(),"pid")==pid)return &e.value();return 0;}
static bool boss(const json&b){string r=S(b,"role");return r=="mgr"||r=="dep";}
// ---- MAS items <-> flat fields. Personal fields never leave this device
static const std::set<string>&skip(const string&t){static const std::set<string> T={"id","project","today","habit","spent","status","doneAt","who","by","ack","askAt","no","links","att","out","wk","mv","fk"},P={"id","goal","log","sh","links","milestones","spent","att","out"},G={"id","project","parent","blocks","fav","open"};return t=="t"?T:t=="p"?P:G;}
static const char*arr(const string&t){return t=="t"?"tasks":t=="p"?"projects":"pages";}
static bool web(const json&l){string u=S(l,"u");return u.rfind("https://",0)==0||u.rfind("http://",0)==0;}
static void list(json&f,const json&o,const char*k){auto i=o.find(k);if(i==o.end()||!i->is_array())return;json ids=json::array();std::set<string> seen;for(auto&x:*i){string d=S(x,"id");if(d.empty()||!seen.insert(d).second)continue;f[string(k)+"/"+d]=x;ids.push_back(d);}f[string(k)+"#"]=ids;}
static json flat(const string&t,const json&o){json f=json::object();auto&s=skip(t);for(auto&e:o.items())if(!s.count(e.key())&&e.key()[0]!='_'&&!e.value().is_null())f[e.key()]=e.value();
 if(t=="t"){f["st"]={S(o,"status","todo"),S(o,"doneAt")};json a=json::object();for(auto k:{"who","by","ack","askAt","no"})if(has(o,k))a[k]=o[k];if(!a.empty())f["as"]=a;}
 if(t!="g"){json l=json::array();if(has(o,"links")&&o["links"].is_array())for(auto&x:o["links"])if(web(x))l.push_back(x);if(!l.empty())f["links"]=l;}
 if(t!="g")for(auto k:{"att","out"})if(has(o,k)&&o[k].is_array())for(auto&x:o[k])if(S(x,"id").size()&&(web(x)||S(x,"k").size()))f[string(k)+":"+S(x,"id")]=x; // a file still only on this PC is not told to anyone
 if(t=="p")list(f,o,"milestones");if(t=="g")list(f,o,"blocks");return f;}
static bool okAtt(const json&x){return x.is_object()&&(has(x,"u")?web(x):hexId(S(x,"id"))&&S(x,"k").size()>0);} // nobody can hand over a path on this PC
void shField(json&o,const string&t,const string&k,const json&v){size_t p;
 if(k=="st"){string s=v.is_array()&&v.size()>1&&v[0].is_string()?v[0].get<string>():"todo",d=v.is_array()&&v.size()>1&&v[1].is_string()?v[1].get<string>():"";o["status"]=s;if(d.empty())o.erase("doneAt");else o["doneAt"]=d;}
 else if(k=="as"){for(auto x:{"who","by","ack","askAt","no"})if(v.is_object()&&v.contains(x))o[x]=v[x];else o.erase(x);}
 else if(k=="root")o["project"]=v;
 else if(k=="links"){json l=json::array();if(v.is_array())for(auto&x:v)if(web(x))l.push_back(x);if(has(o,"links")&&o["links"].is_array())for(auto&x:o["links"])if(!web(x))l.push_back(x);o["links"]=l;}
 else if(k.rfind("att:",0)==0||k.rfind("out:",0)==0){string a=k.substr(0,3),d=k.substr(4);if(!o.contains(a)||!o[a].is_array())o[a]=json::array();auto&l=o[a];for(size_t i=0;i<l.size();i++)if(S(l[i],"id")==d){if(v.is_null())l.erase(i);else if(okAtt(v))l[i]=v;return;}if(okAtt(v))l.push_back(v);}
 else if((p=k.find('/'))!=string::npos){string a=k.substr(0,p),d=k.substr(p+1);if(!o.contains(a)||!o[a].is_array())o[a]=json::array();auto&l=o[a];for(size_t i=0;i<l.size();i++)if(S(l[i],"id")==d){if(v.is_null())l.erase(i);else l[i]=v;return;}if(!v.is_null())l.push_back(v);}
 else if(k.size()&&k.back()=='#'){string a=k.substr(0,k.size()-1);if(!o.contains(a)||!o[a].is_array()||!v.is_array())return;json l=json::array(),r=o[a];for(auto&d:v)for(size_t i=0;i<r.size();i++)if(d==r[i].value("id",json())){l.push_back(r[i]);r.erase(i);break;}for(auto&x:r)l.push_back(x);o[a]=l;}
 else if(v.is_null())o.erase(k);else o[k]=v;}
static bool under(const json&d,const json&g,const string&pid){const json*y=&g;for(int n=0;y&&n<30;n++){if(S(*y,"project")==pid)return true;string p=S(*y,"parent");y=0;if(p.size())for(auto&x:d["pages"])if(S(x,"id")==p){y=&x;break;}}return false;}
// the op both processes understand (the page has the same code in sh.js)
void shApply(json&d,const json&o){for(auto&p:o["p"]){string t=S(p,"t"),id=S(p,"id");auto&a=d[arr(t)];json*x=findBy(a,id);int del=(int)N(p,"del",0);
  if(del){if(!x)continue;if(t=="g"&&del==2){x->erase("project");continue;}json it=*x;for(size_t i=0;i<a.size();i++)if(S(a[i],"id")==id){a.erase(i);break;}it.erase("project");for(auto k:{"who","by","ack","askAt","no","rv"})if(t=="t")it.erase(k);auto&tr=d["trash"];tr.insert(tr.begin(),{{"k",arr(t)},{"item",it},{"at",dayStr()},{"id",newId()}});continue;}
  if(!x){json n={{"id",id}};if(t=="p"){n["status"]="active";n["milestones"]=json::array();}if(t=="g")n["blocks"]=json::array();if(t=="t"){n["status"]="todo";n["project"]=S(p,"pid");}if(t=="t")a.insert(a.begin(),n);else a.push_back(n);x=findBy(a,id);}
  else if(t=="t"&&p.contains("pid"))(*x)["project"]=S(p,"pid");
  for(auto&f:p["f"])if(f[0]!="sh")shField(*x,t,f[0].get<string>(),f[2]);else if(f[2].is_null())x->erase("sh");else(*x)["sh"]=f[2];}
 d["shN"]=o["n"];}
void shEnd(json&d,const string&pid){json*p=findBy(d["projects"],pid);if(!p)return;p->erase("sh");for(auto&t:d["tasks"])if(S(t,"project")==pid&&S(t,"status")!="done")for(auto k:{"who","by","ack","askAt","no","rv","need","prop","pby"})t.erase(k);for(auto&g:d["pages"])if(S(g,"project")==pid)g.erase("project");}
// ---- local changes -> field stamps
static void touch(json&b,json&r,const string&k,const json&v,LONGLONG n){r["f"][k]={v,n};r["d"]=true;b["dirty"]=true;dirtySt=true;ULONGLONG t=GetTickCount64();if(!dirt0)dirt0=t;pushAt=min(t+2000,dirt0+8000);}
static bool gone(const json&r){auto i=O(r,"f").find("_del");return i!=O(r,"f").end()&&(*i)[0].is_number()&&(*i)[0].get<int>()>0;}
static void put(vector<json>&out,const string&t,const string&id,const string&pid,const string&k,const json&old,const json&v){for(auto&p:out)if(S(p,"t")==t&&S(p,"id")==id){p["f"].push_back({k,old,v});return;}json p={{"t",t},{"id",id},{"f",json::array({json::array({k,old,v})})}};if(t=="t")p["pid"]=pid;out.push_back(p);}
static void scan(json&b,const string&key,const json&f,LONGLONG n,bool ro,vector<json>*back,const string&pid){auto&it=b["it"];string t=key.substr(0,1),id=key.substr(2);bool nw=!it.contains(key);if(nw){if(ro)return;it[key]={{"v",0},{"f",json::object()}};}auto&r=it[key];
 if(gone(r)&&!ro)touch(b,r,"_del",0,n);for(auto&e:f.items()){auto q=r["f"].find(e.key());if(q!=r["f"].end()&&(*q)[0]==e.value())continue;if(ro){if(back&&q!=r["f"].end())put(*back,t,id,pid,e.key(),e.value(),(*q)[0]);continue;}touch(b,r,e.key(),e.value(),n);}
 vector<string> lost;for(auto&e:r["f"].items())if(e.key()[0]!='_'&&!e.value()[0].is_null()&&!f.contains(e.key()))lost.push_back(e.key());for(auto&k:lost)if(ro){if(back)put(*back,t,id,pid,k,json(),r["f"][k][0]);}else touch(b,r,k,json(),n);}
static void send(vector<json>&p); // patches -> data
static json myCard(){json c={{"n",S(D["me"],"name")},{"c",S(D["me"],"color")}};string p=S(D["me"],"pic");if(p.size()&&p.size()<60000)c["p"]=p;return c;}
static void stampBox(json&b){string pid=S(b,"pid");json*p=findBy(D["projects"],pid);if(!p||!has(*p,"sh")||B(b,"fresh",false))return;LONGLONG n=nowMs();vector<json> back;bool bo=boss(b);std::set<string> seen;
 scan(b,"p:"+pid,flat("p",*p),n,!bo,&back,pid);if(bo){json c={{"rule",S((*p)["sh"],"rule","all")},{"add",S((*p)["sh"],"add","all")},{"pick",has((*p)["sh"],"pick")?(*p)["sh"]["pick"]:json::array()}};scan(b,"c:"+pid,c,n,false,0,pid);}
 if(has(D,"me"))scan(b,"m:"+mw.id,myCard(),n,false,0,pid);
 for(auto&t:D["tasks"])if(S(t,"project")==pid){string k="t:"+S(t,"id");seen.insert(k);scan(b,k,flat("t",t),n,false,0,pid);}
 for(auto&g:D["pages"])if(under(D,g,pid)){string k="g:"+S(g,"id");seen.insert(k);json f=flat("g",g);bool root=S(g,"project")==pid;if(root)f["root"]=pid;else f["parent"]=S(g,"parent");scan(b,k,f,n,false,0,pid);}
 for(auto&e:b["it"].items()){char t=e.key()[0];if((t=='t'||t=='g')&&!seen.count(e.key())&&!gone(e.value())){int how=t=='g'&&findBy(D["pages"],e.key().substr(2))?2:1;e.value()["f"]=json::object();touch(b,e.value(),"_del",how,n);}}
 if(back.size())send(back);}
static bool gScan(json&out,bool force,bool base);static void gSend(const json&g);
static void stamp(){if(!loaded)return;want=false;for(auto&e:bx().items())stampBox(e.value());if(grp()){json o=json::array();gScan(o,false,false);gSend(o);}}
// ---- applying: every op carries a number the page writes back, so a save made just before it arrived cannot undo it. What is not confirmed yet is kept with the state
static json gStill(const json&g);
static json curVal(const json&d,const json&p,const string&k,bool&have){for(auto&x:d[arr(S(p,"t"))])if(S(x,"id")==S(p,"id")){have=true;if(k=="sh")return x.contains("sh")?x["sh"]:json();if(k=="root")return x.contains("project")?x["project"]:json();if(k=="parent")return x.contains("parent")?x["parent"]:json();json f=flat(S(p,"t"),x);return f.contains(k)?f[k]:json();}have=false;return json();}
// only what still holds the value from before the op, or already the new one
static json still(const json&o0){json o=o0;if(S(o,"op")=="dvApply"){o["g"]=gStill(o0["g"]);return o;}json pp=json::array();for(auto&p:o0["p"]){if(N(p,"del",0)>0){pp.push_back(p);continue;}json f=json::array();for(auto&x:p["f"]){bool h;json c=curVal(D,p,x[0].get<string>(),h);if(!h||c==x[1]||c==x[2])f.push_back(x);}if(f.size()){json q=p;q["f"]=f;pp.push_back(q);}}o["p"]=pp;return o;}
static void sendOp(json o){if(un.size()&&!FindWindowW(DASH_CLASS,0)){json l=un;un=json::array();for(auto&u:l)mutate(still(u["o"]));}int n=(int)N(st,"n",0)+1;st["n"]=n;dirtySt=true;o["n"]=n;if(mutate(o))un.push_back({{"n",n},{"at",(double)GetTickCount64()},{"o",o}});}
static void send(vector<json>&p){if(p.size())sendOp({{"op","shApply"},{"p",p}});}
void shReload(){if(!loaded||(bx().empty()&&!grp()))return;int have=(int)N(D,"shN",0);json keep=json::array();
 for(auto&u:un)if((int)N(u,"n",0)>have){keep.push_back(u);json o=still(u["o"]);int was=have;if(S(o,"op")=="dvApply")dvApply(D,o);else shApply(D,o);D["shN"]=was;}
 if(un.size()!=keep.size())dirtySt=true;un=keep;if(un.empty()&&have<(int)N(st,"n",0)){for(auto&e:bx().items())e.value()["fresh"]=true;needSync=1;nextT=0;if(grp()&&S(st,"hold")!="restore"){st["hold"]="restore";dirtySt=true;gView();}} // an older backup was restored: what the others have wins
 want=true;}
void shLocal(){want=true;}
static json memOf(const json&b){json l=json::array();for(auto&m:b["m"]){string id=S(m,"id");auto i=b["it"].find("m:"+id);json q={{"id",id},{"name",g_en?"Member":"عضو"},{"color","#55555d"},{"role",S(m,"role")}};if(i!=b["it"].end()){auto&f=(*i)["f"];if(f.contains("n")&&f["n"][0].is_string())q["name"]=f["n"][0];if(f.contains("c")&&f["c"][0].is_string())q["color"]=f["c"][0];if(f.contains("p")&&f["p"][0].is_string())q["pic"]=f["p"][0];}if(id==mw.id&&has(D,"me")){q["name"]=S(D["me"],"name");q["color"]=S(D["me"],"color");q.erase("pic");if(S(D["me"],"pic").size())q["pic"]=S(D["me"],"pic");}l.push_back(q);}std::stable_sort(l.begin(),l.end(),[](const json&x,const json&y){auto w=[](const json&z){string r=S(z,"role");return r=="mgr"?0:r=="dep"?1:2;};return w(x)<w(y);});return l;}
static string nameIn(const json&b,const string&id){for(auto&m:memOf(b))if(S(m,"id")==id)return S(m,"name");return g_en?"Someone":"أحد الأعضاء";}
static string colIn(const json&b,const string&id){for(auto&m:memOf(b))if(S(m,"id")==id)return S(m,"color");return "#55555d";}
static json shObj(const json&b){auto g=[&](const char*k,json d){auto i=b["it"].find("c:"+S(b,"pid"));if(i==b["it"].end()||!(*i)["f"].contains(k))return d;json v=(*i)["f"][k][0];return v.is_null()?d:v;};return{{"id",S(b,"id")},{"at",b.value("at",json(0))},{"rule",g("rule","all")},{"add",g("add","all")},{"pick",g("pick",json::array())},{"mem",memOf(b)}};}
static wstring dayTx(const string&d){if(d.size()!=10)return L"";if(d==dayStr())return L_(L"اليوم",L"today");if(d==dayStr(1))return L_(L"بكرة",L"tomorrow");SYSTEMTIME s{};s.wYear=atoi(d.c_str());s.wMonth=atoi(d.c_str()+5);s.wDay=atoi(d.c_str()+8);FILETIME f;if(!SystemTimeToFileTime(&s,&f))return L"";FileTimeToSystemTime(&f,&s);static const wchar_t*A[]={L"الأحد",L"الاثنين",L"الثلاثاء",L"الأربعاء",L"الخميس",L"الجمعة",L"السبت"},*E[]={L"Sun",L"Mon",L"Tue",L"Wed",L"Thu",L"Fri",L"Sat"};return wstring((g_en?E:A)[s.wDayOfWeek])+L" "+std::to_wstring(s.wDay)+L"/"+std::to_wstring(s.wMonth);}
static void ev(const json&e){if(evs.size()<12)evs.push_back(e);}
static json fv(const json&r,const char*k){auto i=r["f"].find(k);return i==r["f"].end()?json():(*i)[0];}
// a task changed by someone else: what is worth telling me
static void tell(json&b,const string&id,const json&o,const json&n,const string&by){if(by==mw.id||gone(n))return;json A=fv(o,"as"),Z=fv(n,"as");string title=S(json{{"x",fv(n,"title")}},"x"),pid=S(b,"pid");auto s0=fv(o,"st"),s1=fv(n,"st");string was=s0.is_array()&&s0[0].is_string()?s0[0].get<string>():"",is=s1.is_array()&&s1[0].is_string()?s1[0].get<string>():"";string due=S(json{{"x",fv(n,"due")}},"x"),du0=S(json{{"x",fv(o,"due")}},"x");
 bool p0=fv(o,"prop")==json(true),p1=fv(n,"prop")==json(true);string pby=S(json{{"x",fv(n,"pby")}},"x"),y0=S(json{{"x",fv(n,"why")}},"x");auto say=[&](const char*k,const wstring&a,const string&b2){ev({{"k",k},{"a",U(a)},{"b",b2},{"n",nameIn(b,by)},{"c",colIn(b,by)},{"id",id},{"pid",pid}});};
 if(p1){if(!p0&&boss(b)&&is!="off")say("prop",W(nameIn(b,by))+L_(L" يقترح مهمة",L" proposes a task"),title);return;}
 if(p0&&pby==mw.id){if(is=="off")say("off",L_(L"ما انقبل اقتراحك",L"Your proposal was declined"),title+(y0.size()?": "+y0:""));else say("padd",L_(L"انقبل اقتراحك",L"Your proposal was approved"),title);return;}
 if(is=="off"){if(was!="off"&&was.size()&&S(Z,"who")==mw.id)say("off",L_(L"انلغت مهمة عندك",L"A task of yours was cancelled"),title+(y0.size()?": "+y0:""));return;}
 if(S(Z,"who")==mw.id&&S(Z,"ack")=="wait"&&is!="done"&&(p0||S(A,"who")!=mw.id||N(A,"askAt",0)!=N(Z,"askAt",0))){string f=S(Z,"by");wstring s=g_en?L"From "+W(nameIn(b,f)):L"وكّلك "+W(nameIn(b,f));if(due.size())s+=g_en?L", due "+dayTx(due):L"، والموعد "+dayTx(due);ev({{"k","ask"},{"a",title},{"b",U(s)},{"n",nameIn(b,f)},{"c",colIn(b,f)},{"id",id},{"pid",pid}});return;}
 if(S(Z,"by")==mw.id&&Z.contains("no")&&(!A.contains("no")||A["no"]!=Z["no"])){string w=S(Z["no"],"id"),y=S(Z["no"],"why");ev({{"k","no"},{"a",g_en?nameIn(b,w)+" declined":nameIn(b,w)+" اعتذر عن مهمة"},{"b",title+(y.size()?": "+y:"")},{"n",nameIn(b,w)},{"c",colIn(b,w)},{"id",id},{"pid",pid}});return;}
 json r0=fv(o,"rv"),r1=fv(n,"rv");if(r1.is_object()&&r1!=r0){string q=S(r1,"s"),w=S(r1,"id");auto in=[&](const string&i){for(auto&m:b["m"])if(S(m,"id")==i)return true;return false;};
  if(q=="wait"&&is!="done"&&w!=mw.id&&(S(Z,"by")==mw.id||(S(b,"role")=="mgr"&&!in(S(Z,"by"))))){ev({{"k","dlv"},{"a",g_en?nameIn(b,w)+" handed in a task":nameIn(b,w)+" سلّم مهمة"},{"b",title},{"n",nameIn(b,w)},{"c",colIn(b,w)},{"id",id},{"pid",pid}});return;}
  if(S(Z,"who")==mw.id&&w!=mw.id&&(q=="ok"||q=="no")){string y=S(r1,"why");ev({{"k",q=="ok"?"ok":"back"},{"a",q=="ok"?(g_en?nameIn(b,w)+" approved your work":nameIn(b,w)+" اعتمد تسليمك"):(g_en?nameIn(b,w)+" sent it back":nameIn(b,w)+" رجّع لك المهمة")},{"b",title+(q=="no"&&y.size()?": "+y:"")},{"n",nameIn(b,w)},{"c",colIn(b,w)},{"id",id},{"pid",pid}});return;}}
 if(is=="done"&&was!="done"&&was.size()&&S(Z,"by")==mw.id&&S(Z,"who").size()&&S(Z,"who")!=mw.id){string w=S(Z,"who");ev({{"k","done"},{"a",g_en?nameIn(b,w)+" finished a task":nameIn(b,w)+" خلص مهمة"},{"b",title},{"n",nameIn(b,w)},{"c",colIn(b,w)},{"id",id},{"pid",pid}});return;}
 if(S(Z,"who")==mw.id&&S(Z,"ack")=="ok"&&S(A,"ack")=="ok"&&is!="done"&&due!=du0&&!fv(o,"title").is_null()){wstring a=due.empty()?L_(L"انشال موعد المهمة",L"No due date any more"):(g_en?L"Now due "+dayTx(due):L"الموعد صار "+dayTx(due));wstring s=W(title);if(du0.size())s+=(g_en?L", was ":L"، كان ")+dayTx(du0);ev({{"k","due"},{"a",U(a)},{"b",U(s)},{"n",nameIn(b,by)},{"c",colIn(b,by)},{"id",id},{"pid",pid}});}}
static void view();static void files();static void fileCmd(const string&,const string&);static string fSent;
static void endBox(const string&id,const char*why){auto i=bx().find(id);if(i==bx().end())return;
#ifdef MASTEST
 {FILE*f=_wfopen((dataDir()+L"\\req.log").c_str(),L"a");if(f){fprintf(f,"endBox %s %s\n",id.substr(0,6).c_str(),why?why:"-");fclose(f);}}
#endif
 string pid=S(*i,"pid"),t;bool twin=false;for(auto&e:bx().items())twin|=e.key()!=id&&S(e.value(),"pid")==pid;if(auto*p=findBy(D["projects"],pid);p&&!twin){t=S(*p,"title");mutate({{"op","shEnd"},{"id",pid}});}bx().erase(i);dirtySt=true;json q=json::array();for(auto&c:st["q"])if(S(c,"box")!=id)q.push_back(c);st["q"]=q;if(why&&t.size())ev({{"k","end"},{"a",string(why)=="out"?(g_en?"The project is no longer shared with you":"توقفت مشاركة المشروع معك"):why},{"b",t},{"n",""},{"c","#55555d"},{"pid",pid}});}
static void merge(json&b,const json&x){vector<json> out;bool fresh=B(b,"fresh",false);if(B(b,"ending",false))return;if(S(b,"pid").empty())for(auto&i:x["i"])if(S(i,"t")=="p")b["pid"]=S(i,"id");string pid=S(b,"pid");if(pid.empty()||(!fresh&&!findBy(D["projects"],pid)))return;auto&it=b["it"];if(!fresh)stampBox(b);
 for(auto&e:O(x,"K").items())b["K"][e.key()]=e.value();if(x.contains("role"))b["role"]=x["role"];
 for(auto&i:x["i"]){string t=S(i,"t"),id=S(i,"id"),key=t+":"+id;if(t.size()!=1||!strchr("ptgcm",t[0])||id.empty())continue;if(!it.contains(key))it[key]={{"v",0},{"f",json::object()}};auto&r=it[key];json before=r;bool ahead=false;
  for(auto&f:i["f"].items()){if(!f.value().is_array()||f.value().size()!=2||!f.value()[1].is_number())continue;auto c=r["f"].find(f.key());double tn=f.value()[1].get<double>(),to=c==r["f"].end()?-1:(*c)[1].get<double>();if(tn>to||(tn==to&&f.value()[0].dump()>(*c)[0].dump())){json old=c==r["f"].end()?json():(*c)[0];r["f"][f.key()]=f.value();if(!fresh&&strchr("ptg",t[0])&&f.key()[0]!='_'&&old!=f.value()[0])put(out,t,id,pid,f.key(),old,f.value()[0]);}else if(tn<to)ahead=true;}
  for(auto&f:r["f"].items())if(!i["f"].contains(f.key())&&!fresh)ahead=true;
  r["v"]=i["v"];bool g0=gone(before),g1=gone(r);if(g1){json d=r["f"]["_del"];r["f"]=json::object({{"_del",d}});r["d"]=!i["f"].contains("_del")||i["f"]["_del"]!=d;for(size_t k=0;k<out.size();k++)if(S(out[k],"t")==t&&S(out[k],"id")==id){out.erase(out.begin()+k);break;}if(!g0&&!fresh)out.push_back({{"t",t},{"id",id},{"del",d[0]}});}
  else{r["d"]=ahead;if(g0&&!fresh){for(size_t k=0;k<out.size();k++)if(S(out[k],"t")==t&&S(out[k],"id")==id){out.erase(out.begin()+k);break;}for(auto&f:r["f"].items())if(f.key()[0]!='_'&&!f.value()[0].is_null())put(out,t,id,pid,f.key(),json(),f.value()[0]);}}
  if(B(r,"d",false))b["dirty"]=true;if(t=="t"&&!fresh)tell(b,id,before,r,S(i,"by"));else if(t=="t"&&fresh&&!B(b,"mine",false))tell(b,id,{{"f",json::object()}},r,S(i,"by"));}
 b["cur"]=x["cur"];if(x.contains("f"))b["f"]=x["f"];
 if(x.contains("m")){std::set<string> oldR;if(has(b,"v"))for(auto&v:b["v"])if(v.contains("rq"))oldR.insert(S(v,"id"));b["m"]=x["m"];b["a"]=x["a"];b["e"]=x["e"];b["r"]=x["r"];b["v"]=x["v"];for(auto&m:b["m"])if(S(m,"id")==mw.id)b["role"]=m["role"];
  if(boss(b))for(auto&v:b["v"])if(v.contains("rq")&&!oldR.count(S(v,"id"))){json*p=findBy(D["projects"],pid);ev({{"k","join"},{"a",S(v["rq"],"n")+(g_en?" wants to join":" يبي ينضم")},{"b",p?S(*p,"title"):""},{"n",S(v["rq"],"n")},{"c",S(v["rq"],"c")},{"pid",pid}});}}
 if(fresh){ // everything the others have, laid over whatever is here
  for(auto&e:it.items()){string t=e.key().substr(0,1),id=e.key().substr(2);if(!strchr("ptg",t[0]))continue;json*x2=0;for(auto&z:D[arr(t)])if(S(z,"id")==id)x2=&z;if(gone(e.value())){if(x2&&(t=="t"?S(*x2,"project")==pid:t=="g"&&under(D,*x2,pid)))out.push_back({{"t",t},{"id",id},{"del",e.value()["f"]["_del"][0]}});continue;}json h=x2?flat(t,*x2):json::object();if(x2&&t=="g"&&S(*x2,"project")==pid)h["root"]=pid;if(x2&&t=="g"&&has(*x2,"parent"))h["parent"]=(*x2)["parent"];for(auto&f:e.value()["f"].items())if(f.key()[0]!='_'){json c=h.contains(f.key())?h[f.key()]:json();if(c!=f.value()[0])put(out,t,id,pid,f.key(),c,f.value()[0]);}if(!x2&&t=="t"&&e.value()["f"].empty())put(out,t,id,pid,"at",json(),dayStr());}
  b.erase("fresh");b["mine"]=true;}
 bool pend=false;for(auto&c:st["q"])if(S(c,"box")==S(b,"id")&&(S(c,"t")=="role"||S(c,"t")=="drop"))pend=true;
 json*p=findBy(D["projects"],pid);if(!pend&&b.contains("m")&&(p||fresh)){json n=shObj(b),o=p&&has(*p,"sh")?(*p)["sh"]:json();if(p||it.contains("p:"+pid))if(o!=n)put(out,"p",pid,pid,"sh",o,n);}
 std::stable_sort(out.begin(),out.end(),[](const json&a,const json&c){auto w=[](const json&z){return S(z,"t")=="p"?0:1;};return w(a)<w(c);});
 // block and milestone order goes last inside each item
 for(auto&q:out)if(q.contains("f")){json l=json::array(),z=json::array();for(auto&f:q["f"])(f[0].get<string>().back()=='#'?z:l).push_back(f);for(auto&f:z)l.push_back(f);q["f"]=l;}
 dirtySt=true;send(out);view();}
// ---- what the window shows about links, requests and joining
static string codeNum(const Bin&s,const string&who){Bin h=sha("mas-num"+s+who);unsigned v=((unsigned)(BYTE)h[0]<<24|(BYTE)h[1]<<16|(BYTE)h[2]<<8|(BYTE)h[3])%1000000;char b[12];snprintf(b,12,"%03u %03u",v/1000,v%1000);return b;}
static bool oldNum(const Bin&s,const string&who){return(BYTE)sha("mas-num"+s+who)[0]>127;} // up to 2.1 these numbers were shown with more digits in front; the last six are the same
static string linkOf(const string&s){string h=hostUrl();return(h.find(':')==string::npos?"https://":"http://")+h+"/j#"+s;}
static string lastErr;
static void view(){HWND d=FindWindowW(DASH_CLASS,0);if(!d||!loaded)return;json o={{"op","_sh"},{"me",mw.id},{"off",failN>0},{"err",lastErr},{"b",json::object()},{"j",json::array()}};lastErr.clear();
 for(auto&e:bx().items()){auto&b=e.value();json l=json::array(),r=json::array();if(has(b,"v"))for(auto&v:b["v"]){Bin s=un64(S(v,"S"));if(N(v,"exp",0)<nowMs())continue;if(v.contains("rq"))r.push_back({{"id",S(v,"id")},{"n",S(v["rq"],"n")},{"c",S(v["rq"],"c")},{"num",codeNum(s,S(v["rq"],"who"))},{"ln",oldNum(s,S(v["rq"],"who"))},{"at",v["rq"]["at"]}});else l.push_back({{"id",S(v,"id")},{"url",linkOf(S(v,"S"))},{"exp",v["exp"]}});}int w=0;for(auto&c:st["q"])w+=S(c,"box")==e.key()&&S(c,"t")=="inv";o["b"][S(b,"pid")]={{"l",l},{"r",r},{"w",w},{"new",B(b,"new",false)},{"dirty",B(b,"dirty",false)}};}
 for(auto&j:st["j"])o["j"].push_back({{"code",S(j,"S")},{"n",S(j,"n")},{"t",S(j,"t")},{"c",S(j,"c")},{"st",j["st"]},{"num",codeNum(un64(S(j,"S")),mw.id)},{"ln",oldNum(un64(S(j,"S")),mw.id)}});sendJson(d,o);}
static string invId(const Bin&s){return hx(sha("mas-inv"+s)).substr(0,32);}
static void queue(const json&c){st["q"].push_back(c);dirtySt=true;nextT=0;}
void shCmd(const json&j){string a=S(j,"a"),pid=S(j,"pid");if(!loaded&&!shInit(a!="view"))return;if(!ident()){lastErr="key";view();return;}
 if(a=="me"||a=="view"){fSent.clear();view();if(bx().size()||grp())files();if(bx().size()||st["j"].size())nextT=0;return;}
 if(a=="fget"||a=="fstop"){fileCmd(a,S(j,"id"));return;}
 if(a=="share"){if(!findBy(D["projects"],pid)){D=loadData();shReload();}if(boxOf(pid)||!findBy(D["projects"],pid)){view();return;}string id=hx(rnd(16));bx()[id]={{"id",id},{"pid",pid},{"new",true},{"at",(double)nowMs()},{"K",{{"1",b64(rnd(32))}}},{"e",1},{"a",0},{"r",0},{"cur",0},{"role","mgr"},{"mine",true},{"it",json::object()},{"m",json::array({{{"id",mw.id},{"dh",mw.dpub},{"role","mgr"}}})},{"v",json::array()}};queue({{"t","box"},{"box",id}});want=true;view();return;}
 json*b=boxOf(pid);if(b){string id=S(*b,"id");
  if(a=="inv")queue({{"t","inv"},{"box",id},{"S",b64(rnd(16))}});
  else if(a=="invdel"){queue({{"t","invdel"},{"box",id},{"id",S(j,"id")}});json l=json::array();for(auto&v:(*b)["v"])if(S(v,"id")!=S(j,"id"))l.push_back(v);(*b)["v"]=l;}
  else if(a=="ans"){for(auto&v:(*b)["v"])if(S(v,"id")==S(j,"id")&&v.contains("rq")){json c={{"t","ans"},{"box",id},{"id",S(j,"id")},{"ok",B(j,"ok",false)},{"rq",v["rq"]}};queue(c);}json l=json::array();for(auto&v:(*b)["v"])if(S(v,"id")!=S(j,"id"))l.push_back(v);(*b)["v"]=l;}
  else if(a=="role"||a=="drop")queue({{"t",a},{"box",id},{"id",S(j,"id")},{"role",S(j,"role")}});
  else if(a=="leave"||a=="stop"){D=loadData();shReload();stampBox(*b);if(B(*b,"new",false))endBox(id,0);else{(*b)["ending"]=true;queue({{"t",a},{"box",id}});}}
  view();return;}
 if(a=="card"){Bin s=un64(S(j,"code"));if(s.size()!=16){lastErr="link";view();return;}string iv=invId(s);for(auto&x:st["j"])if(S(x,"id")==iv){view();return;}job={{"card",b64(s)}};nextT=0;}
 else if(a=="join"){Bin s=un64(S(j,"code"));if(s.size()!=16||!has(D,"me"))return;json q=json::array();for(auto&x:st["j"])if(S(x,"S")!=b64(s))q.push_back(x);q.push_back({{"id",invId(s)},{"S",b64(s)},{"n",S(j,"n")},{"t",S(j,"t")},{"c",S(j,"c")},{"st",0}});st["j"]=q;queue({{"t","join"},{"S",b64(s)}});view();}
 else if(a=="unjoin"){json q=json::array();for(auto&x:st["j"])if(S(x,"S")!=S(j,"code"))q.push_back(x);st["j"]=q;dirtySt=true;view();}}
// ---- the loop: one job at a time
static DWORD WINAPI worker(void*p){json*j=(json*)p;json*r=new json;try{*r=runJob(*j);}catch(...){*r={{"k",S(*j,"k")},{"code",0}};}delete j;if(!PostMessageW(g_isl,WM_SHARE,0,(LPARAM)r))delete r;return 0;}
// ---- which files to send, fetch or ask for again
static json&G();
static json curF;static bool busyF=false;struct FTry{ULONGLONG next=0,seen=0,ask=0,self=0;int n=0,sn=0;string err;};static std::map<string,FTry> ft;
static bool here(const json&a){wstring f=filePath(S(a,"id"),S(a,"t"));return f.size()&&GetFileAttributesW(f.c_str())!=INVALID_FILE_ATTRIBUTES;}
static DWORD WINAPI fworker(void*p){json*j=(json*)p;json*r=new json;try{*r=fileJob(*j);}catch(...){*r={{"k",S(*j,"k")},{"id",S(*j,"id")},{"box",S(*j,"box")},{"own",B(*j,"own",false)},{"code",0}};}delete j;if(!PostMessageW(g_isl,WM_SHARE,1,(LPARAM)r))delete r;return 0;}
template<class F>static void eachIn(const json&o,F f){for(auto k:{"att","out"}){auto i=o.find(k);if(i!=o.end()&&i->is_array())for(auto&a:*i)if(hexId(S(a,"id"))&&S(a,"k").size())f(a);}}
template<class F>static void eachFile(const string&pid,F f){if(auto*p=findBy(D["projects"],pid))eachIn(*p,f);for(auto&t:D["tasks"])if(S(t,"project")==pid)eachIn(t,f);}
// what nobody else shares: it goes between this person's own devices, in a lane of their group
template<class F>static void eachOwn(F f){std::set<string> sh;for(auto&e:bx().items())if(!B(e.value(),"ending",false))sh.insert(S(e.value(),"pid"));std::set<string> mine{""};for(auto&p:D["projects"])if(!sh.count(S(p,"id"))&&!has(p,"sh")){mine.insert(S(p,"id"));eachIn(p,f);}for(auto&t:D["tasks"])if(mine.count(S(t,"project")))eachIn(t,f);}
static bool twoDev(){int n=0;if(grp()&&has(G(),"m"))for(auto&m:G()["m"])n+=S(m,"kind")=="dev";return n>1;}
static json&sub(const char*k){if(!st.contains(k)||!st[k].is_object())st[k]=json::object();return st[k];}
/* A file somebody else put in a shared project is only fetched when it is asked for (fget), and what was fetched that way is a passing copy: "cache" remembers when it was last opened.
   My own files, from any of my devices, come by themselves and stay */
static void files(){HWND d=FindWindowW(DASH_CLASS,0);ULONGLONG n=GetTickCount64();json go,show=json::object();auto&fl=sub("fl");auto&ask=sub("ask");std::set<string> used;string gid=grp()?S(G(),"id"):"";bool two=twoDev();
 auto lane=[&](const string&id,json*F,bool own,const json&a){string i=S(a,"id");used.insert(i);bool h=here(a);int v=0;double vn=1;if(F&&F->is_array())for(auto&x:*F)if(S(x,"id")==i){v=(int)N(x,"st",0);vn=N(x,"n",1);}auto&t=ft[i];json j;bool me_=S(a,"by")==mw.id,pr=ask.contains(i);int pc=max(1,(int)((N(a,"z",0)+FPC-1)/FPC));
   if(h){t.seen=0;if(pr&&!(busyF&&S(curF,"id")==i)){ask.erase(i);dirtySt=true;}if(v==1)j={{"k","fgot"}};else if(v==3||(own?two&&S(fl,i.c_str())!=gid:me_&&!fl.contains(i)))j={{"k","fup"},{"path",U(filePath(i,S(a,"t")))}};}
   else if(!own&&!me_&&!pr){show[i]={"r",0};return;}
   else if(own&&!two&&!v)return;
   else if(v==1)j={{"k","fdn"},{"n",vn},{"name",S(a,"t")}};else if(!own&&grp()&&me_&&n>=t.self){t.self=n+(t.sn<15?8000:t.sn<45?60000:600000);t.sn++;j={{"k","fdn"},{"n",pc},{"name",S(a,"t")}};} // my own phone put it there: the mailbox does not list it for me, but gives it
   else if(!own&&!me_&&!t.sn)j={{"k","fdn"},{"n",pc},{"name",S(a,"t")},{"try",1}}; // it was here once: the mailbox may still have it
   else{if(!t.seen)t.seen=n;if((pr||n>t.seen+20000)&&n>=t.ask)j={{"k","fwant"}};}
   bool mine=busyF&&S(curF,"id")==i;string k=S(curF,"k"),x=mine&&k=="fup"?"up":mine&&k=="fdn"?"dn":!h?(pr?(failN?"n":t.ask>n?"a":"dn"):"w"):!j.is_null()&&S(j,"k")=="fup"&&v!=3?(t.err=="space"||t.err=="many"?"sp":t.err=="read"?"":"q"):"";if(x.size())show[i]={x,mine?(int)fAt:0};
   if(!j.is_null()&&n>=t.next&&(go.is_null()||(pr&&!go.contains("pr")))){j["id"]=i;j["box"]=id;j["key"]=S(a,"k");if(own)j["own"]=true;if(!own&&!me_)j["far"]=1;if(pr)j["pr"]=1;go=j;}};
 for(auto&e:bx().items()){auto&b=e.value();string id=S(b,"id");if(B(b,"new",false)||B(b,"fresh",false)||B(b,"ending",false))continue;eachFile(S(b,"pid"),[&](const json&a){lane(id,has(b,"f")?&b["f"]:0,false,a);});}
 if(gid.size())eachOwn([&](const json&a){lane(gid,has(G(),"f")?&G()["f"]:0,true,a);});
 if(go.is_null())for(auto&e:fl.items()){string w=e.value().is_string()?e.value().get<string>():"";bool own=w.size()&&w==gid;if(!used.count(e.key())&&n>=ft[e.key()].next&&(own||bx().contains(w))){bool any=false;auto f=[&](const json&a){any|=S(a,"id")==e.key();};for(auto k:{"projects","tasks"})for(auto&o:D[k])eachIn(o,f);if(own)for(auto&x:D["trash"])if(x.contains("item")&&x["item"].is_object())eachIn(x["item"],f);if(!any)go={{"k","fdel"},{"id",e.key()},{"box",w},{"own",own}};break;}}
 if(d){string s=show.dump();if(s!=fSent){fSent=s;sendJson(d,{{"op","_shF"},{"f",show}});}}else fSent.clear();
 if(busyF||go.is_null()||failN)return;if(go.contains("try"))ft[S(go,"id")].sn=1;curF=go;busyF=true;fStop=0;HANDLE h=CreateThread(0,0,fworker,new json(go),0,0);if(h)CloseHandle(h);else busyF=false;}
// the window asks for a file (or only opens one that is here), or changes its mind
static void fileCmd(const string&a,const string&id){if(!hexId(id))return;auto&ask=sub("ask");auto&t=ft[id];if(a=="fget"){auto&c=sub("cache");if(c.contains(id))c[id]=(double)nowMs();bool h=GetFileAttributesW((filesDir()+L"\\"+W(id)).c_str())!=INVALID_FILE_ATTRIBUTES;ask[id]=(double)nowMs();if(!h){t.sn=0;t.self=0;t.ask=0;}t.next=0;t.n=0;t.err.clear();}else{ask.erase(id);if(busyF&&S(curF,"id")==id&&S(curF,"k")=="fdn")fStop=1;}dirtySt=true;files();}
static void fileDone(const json&r){
#ifdef MASTEST
 {FILE*f=_wfopen((dataDir()+L"\\files.log").c_str(),L"a");if(f){fprintf(f,"%s %s\n",dayStr().c_str(),r.dump().c_str());fclose(f);}}
#endif
 bool his=curF.contains("far"),pr=curF.contains("pr");busyF=false;curF=json();string id=S(r,"id"),k=S(r,"k"),e=S(r,"err");int c=(int)N(r,"code",0);auto&t=ft[id];ULONGLONG n=GetTickCount64();auto i=bx().find(S(r,"box"));auto drop=[&]{bool own=B(r,"own",false);if(own?!grp()||!has(G(),"f"):i==bx().end()||!has(*i,"f"))return;json&F=own?G()["f"]:(*i)["f"];json l=json::array();for(auto&x:F)if(S(x,"id")!=id)l.push_back(x);F=l;dirtySt=true;};bool ok=c==200&&e.empty();
 if(k=="fdel"){if(ok||c==403||c==404){st["fl"].erase(id);dirtySt=true;}t.next=n+600000;return;}
 if(ok||(k=="fdn"&&B(r,"here",false))){t.n=0;t.err.clear();t.next=0;if(k=="fwant")t.ask=n+(pr?300000:21600000);if(k=="fup"){st["fl"][id]=S(r,"box");dirtySt=true;}if(k!="fwant")drop();if(k=="fdn"){if(B(r,"own",false))st["fl"][id]=S(r,"box");else if(his)sub("cache")[id]=(double)nowMs();sub("ask").erase(id);dirtySt=true;if(!ok)t.next=n+30000;}}
 else if(e=="stop"){t.err.clear();t.next=0;}
 else{t.err=e;if(c==404&&e=="gone"){drop();t.next=0;t.seen=n;t.ask=0;}else if(B(r,"own",false)&&(c==409||c==403||c==404)){t.err=e;t.next=n+900000;}else if(c==409||c==403){needSync=1;t.next=n+20000;}else{t.n++;if(e=="soon"||c==0)t.sn=0;t.next=n+min((ULONGLONG)3600000,(ULONGLONG)(e=="space"||e=="many"||c>=500?300000:e=="read"||e=="disk"||e=="bad"?600000:8000)<<min(t.n-1,8));}}
 files();}
static void dropDir(const wstring&d){WIN32_FIND_DATAW w;HANDLE g=FindFirstFileW((d+L"\\*").c_str(),&w);if(g!=INVALID_HANDLE_VALUE){do if(!(w.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){wstring p=d+L"\\"+w.cFileName;SetFileAttributesW(p.c_str(),FILE_ATTRIBUTE_NORMAL);DeleteFileW(p.c_str());}while(FindNextFileW(g,&w));FindClose(g);}RemoveDirectoryW(d.c_str());}
/* the passing copies: two weeks without being opened, or the longest unopened once they pass 300 MB. Never one that was handed in and waits for an answer, nor one of my own */
static void trim(){static ULONGLONG last=0;ULONGLONG n=GetTickCount64();if(last&&n<last+600000)return;last=n;auto&c=sub("cache");if(c.empty())return;std::set<string> keep;for(auto&t:D["tasks"])if(has(t,"rv")&&S(t["rv"],"s")=="wait")eachIn(t,[&](const json&a){keep.insert(S(a,"id"));});
 double age=14*86400000.,cap=300e6,sum=0,now=(double)nowMs();
#ifdef MASTEST
 {wchar_t b[32];if(GetEnvironmentVariableW(L"MAS_CACHE",b,32))cap=_wtof(b);last=n>590000?n-590000:1;}
#endif
 struct X{double at,z;string id;};vector<X> l;vector<string> gone;for(auto&e:c.items()){wstring d=filesDir()+L"\\"+W(e.key());if(!hexId(e.key())||GetFileAttributesW(d.c_str())==INVALID_FILE_ATTRIBUTES){gone.push_back(e.key());continue;}double z=0;WIN32_FIND_DATAW w;HANDLE h=FindFirstFileW((d+L"\\*").c_str(),&w);if(h!=INVALID_HANDLE_VALUE){do z+=w.nFileSizeHigh*4294967296.+w.nFileSizeLow;while(FindNextFileW(h,&w));FindClose(h);}sum+=z;l.push_back({e.value().is_number()?e.value().get<double>():0,z,e.key()});}
 std::sort(l.begin(),l.end(),[](const X&a,const X&b){return a.at<b.at;});for(auto&x:l)if((sum>cap||x.at<now-age)&&!keep.count(x.id)&&!(busyF&&S(curF,"id")==x.id)&&x.at<now-60000){dropDir(filesDir()+L"\\"+W(x.id));if(GetFileAttributesW((filesDir()+L"\\"+W(x.id)).c_str())!=INVALID_FILE_ATTRIBUTES)continue;ft[x.id]=FTry();sum-=x.z;gone.push_back(x.id);}
 for(auto&i:gone)c.erase(i);if(gone.size())dirtySt=true;}
// copies nobody points at any more are thrown away after a month
static void sweep(){static ULONGLONG last=0;ULONGLONG n=GetTickCount64();if(last&&n<last+86400000)return;last=n;std::set<string> ids;auto go=[&](const json&o){for(auto k:{"att","out"}){auto i=o.find(k);if(i!=o.end()&&i->is_array())for(auto&a:*i)ids.insert(S(a,"id"));}};for(auto k:{"tasks","projects"})for(auto&o:D[k])go(o);for(auto&x:D["trash"])if(x.contains("item")&&x["item"].is_object())go(x["item"]);
 WIN32_FIND_DATAW w;FILETIME f;GetSystemTimeAsFileTime(&f);auto q=[](FILETIME a){return(ULONGLONG)a.dwHighDateTime<<32|a.dwLowDateTime;};HANDLE h=FindFirstFileW((dataDir()+L"\\Files\\*").c_str(),&w);if(h==INVALID_HANDLE_VALUE)return;vector<wstring> v;do{string id=U(w.cFileName);if(hexId(id)&&!ids.count(id)&&q(f)>q(w.ftCreationTime)+30ull*864000000000ull)v.push_back(filesDir()+L"\\"+w.cFileName);}while(FindNextFileW(h,&w));FindClose(h);
 for(auto&d:v)dropDir(d);}
static json cur;static void launch(json j,const json&c=json()){cur=c;busy=true;HANDLE h=CreateThread(0,0,worker,new json(std::move(j)),0,0);if(h)CloseHandle(h);else busy=false;}
static void HWNDmsg(const json&o){HWND d=FindWindowW(DASH_CLASS,0);if(d)sendJson(d,o);}
static void step();
#include "dev.hpp"
static json memJob(json&b){json x={{"id",b["id"]},{"cur",b["cur"]},{"a",b["a"]},{"r",b["r"]},{"K",b["K"]}};if(B(b,"fresh",false))x["all"]=true;return x;}
static void popQ(){if(st["q"].size())st["q"].erase(0);dirtySt=true;}
static bool startCmd(){auto&q=st["q"];while(q.size()){json c=q[0];string t=S(c,"t"),id=S(c,"box");json*b=0;if(id.size()){auto i=bx().find(id);if(i==bx().end()){popQ();continue;}b=&*i;}json body;string path="/box/"+id;
  if(t=="box"){string w=wrapFor(mw.dpub,id,1,un64(S((*b)["K"],"1")));body={{"id",id},{"w",w}};path="/box";}
  else if(t=="join"){Bin s=un64(S(c,"S"));string iv=invId(s);json d={{"pub",mw.pub},{"dh",mw.dpub},{"n",S(O(D,"me"),"name")},{"c",S(O(D,"me"),"color")}};body={{"d",seal(sha("mas-join"+s),iv,d.dump(-1,' ',false,json::error_handler_t::replace))}};path="/inv/"+iv+"/join";}
  else if(t=="inv"){Bin s=un64(S(c,"S"));string iv=invId(s);json*p=findBy(D["projects"],S(*b,"pid"));json d={{"n",S(O(D,"me"),"name")},{"c",S(O(D,"me"),"color")},{"t",p?S(*p,"title"):""}};body={{"id",iv},{"c",seal(sha("mas-card"+s),"card",d.dump(-1,' ',false,json::error_handler_t::replace))},{"x",seal(un64(S((*b)["K"],"1")),id+"|inv|"+iv,s)}};path+="/inv";}
  else if(t=="invdel"){body={{"op","del"},{"id",c["id"]}};path+="/inv";}
  else if(t=="ans"){body={{"id",c["id"]},{"ok",B(c,"ok",false)?1:0}};if(B(c,"ok",false)){body["who"]=c["rq"]["who"];body["w"]=json::array();for(auto&e:(*b)["K"].items()){int n=atoi(e.key().c_str());body["w"].push_back({{"e",n},{"w",wrapFor(S(c["rq"],"dh"),id,n,un64(e.value().get<string>()))}});}}path+="/ans";}
  else if(t=="role"){body={{"op","role"},{"id",c["id"]},{"role",c["role"]}};path+="/acl";}
  else if(t=="drop"){int e=(int)N(*b,"e",1)+1;Bin K=rnd(32);body={{"op","drop"},{"id",c["id"]},{"e",e},{"w",json::object()}};for(auto&m:(*b)["m"])if(S(m,"id")!=S(c,"id")&&(S(m,"id")==mw.id||(*b)["it"].contains("m:"+S(m,"id"))))body["w"][S(m,"id")]=wrapFor(S(m,"dh"),id,e,K);c["K"]=b64(K);c["e"]=e;path+="/acl";}
  else if(t=="leave"||t=="stop"){if(t=="leave"&&B(*b,"dirty",false)&&N(c,"n",0)<12){q[0]["n"]=N(c,"n",0)+1;return false;}body={{"op",t}};path+="/acl";}else{popQ();continue;}
  launch({{"k","cmd"},{"path",path},{"body",body}},c);return true;}return false;}
static bool startPush(){for(auto&e:bx().items()){auto&b=e.value();if(!B(b,"dirty",false)||B(b,"new",false)||B(b,"fresh",false))continue;int ep=(int)N(b,"e",1);string K=S(b["K"],str(ep).c_str());if(K.empty()){needSync=1;continue;}json l=json::array();size_t z=0;bool more=false,bo=boss(b);
  for(auto&i:b["it"].items()){auto&r=i.value();if(!B(r,"d",false))continue;string t=i.key().substr(0,1);if((t=="p"||t=="c")&&!bo){r["d"]=false;continue;}if(l.size()>=20||z>1200000){more=true;break;}size_t n=r["f"].dump(-1,' ',false,json::error_handler_t::replace).size();if(n>440000){r["d"]=false;if(!B(r,"big",false)){r["big"]=true;ev({{"k","end"},{"a",g_en?"Too big to share":"كبيرة وما تنشارك"},{"b",S(json{{"x",fv(r,"title")}},"x")},{"n",""},{"c","#55555d"},{"pid",S(b,"pid")}});}continue;}z+=n;l.push_back({{"t",t},{"id",i.key().substr(2)},{"v",r["v"]},{"f",r["f"]},{"m",t=="p"||t=="c"}});}
  if(l.empty()){b["dirty"]=false;dirtySt=true;continue;}json c={{"t","push"},{"box",e.key()},{"i",json::array()},{"more",more}};for(auto&x:l)c["i"].push_back({{"key",S(x,"t")+":"+S(x,"id")},{"f",x["f"]}});launch({{"k","push"},{"box",e.key()},{"e",ep},{"K",K},{"K1",S(b["K"],"1")},{"i",l}},c);return true;}return false;}
static bool startSync(){json b=json::array(),j=json::array();for(auto&e:bx().items())if(!B(e.value(),"new",false))b.push_back(memJob(e.value()));for(auto&x:st["j"])if(N(x,"st",0)==1)j.push_back(S(x,"id"));if(b.empty()&&j.empty()&&!grp())return false;json q={{"k","sync"},{"b",b},{"j",j}};if(grp()){bool old=(double)nowMs()-N(G(),"at",0)>150*864e5;q["g"]=gJob(old);}launch(q);return true;}
static void step(){if(busy||!loaded)return;ULONGLONG n=GetTickCount64();if(want)stamp();if(dirtySt)stSave();
 for(auto&u:un)if(n>N(u,"at",0)+9000){u["at"]=(double)n;if(!mutate(still(u["o"])))un=json::array();break;} // the window never confirmed: say it again
 if(n<nextT)return;if(job.is_object()&&job.contains("card")){Bin s=un64(S(job,"card"));json c={{"t","card"},{"S",S(job,"card")}};job=json();launch({{"k","cmd"},{"path","/card/"+invId(s)},{"open",true}},c);return;}
 if(gStep())return;
 if(needSync){needSync=0;if(startSync())return;}
 if(startCmd())return;if(n>=pushAt){dirt0=0;if(startPush())return;}static ULONGLONG lastS=0;HWND d=FindWindowW(DASH_CLASS,0);bool seen=d&&!IsIconic(d);bool wait=false;for(auto&x:st["j"])wait|=N(x,"st",0)==1;for(auto&e:bx().items())wait|=has(e.value(),"v")&&e.value()["v"].size()>0;ULONGLONG gap=gFast()&&seen?3000:seen?(wait?6000:15000):wait?20000:60000;if(!seen&&!wait){LASTINPUTINFO l{sizeof l};if(GetLastInputInfo(&l)&&GetTickCount()-l.dwTime>900000)gap=180000;} /* nobody is at the PC */if(n>=lastS+gap||!lastS){lastS=n;startSync();}}
void shSave(){if(loaded&&dirtySt)stSave();}
void shTick(){if(!loaded||g_ending)return;if(bx().empty()&&st["j"].empty()&&st["q"].empty()&&!job.is_object()&&!grp()&&!st.contains("join")&&gq.empty()){if(dirtySt)stSave();return;}step();
 if(evs.size()&&shShow(evs.front()))evs.pop_front();
 static int kf=0;if((bx().size()||grp())&&(busyF||++kf%3==0)){files();sweep();trim();}
 static int k=0;if(++k%60)return;double now=(double)nowMs();for(auto&e:bx().items()){auto&b=e.value();string pid=S(b,"pid");for(auto&t:D["tasks"])if(S(t,"project")==pid&&S(t,"ack")=="wait"&&openT(t)&&N(t,"askAt",now)<now-86400000.){string w=S(t,"who"),y=S(t,"by"),key=S(t,"id")+str((int)(N(t,"askAt",0)/1000));bool mineA=w==mw.id;if(!mineA&&y!=mw.id)continue;if(b.contains("rem")&&b["rem"].contains(key))continue;b["rem"][key]=1;dirtySt=true;
   if(mineA)ev({{"k","ask"},{"a",g_en?nameIn(b,y)+" is waiting for you":nameIn(b,y)+" ينتظر ردك"},{"b",S(t,"title")},{"n",nameIn(b,y)},{"c",colIn(b,y)},{"id",S(t,"id")},{"pid",pid}});else ev({{"k","late"},{"a",g_en?nameIn(b,w)+" has not answered":nameIn(b,w)+" ما رد للحين"},{"b",S(t,"title")},{"n",nameIn(b,w)},{"c",colIn(b,w)},{"id",S(t,"id")},{"pid",pid}});}}}
void shDone(json*rp,bool file){json r=std::move(*rp);delete rp;if(file){if(loaded)fileDone(r);return;}busy=false;
#ifdef MASTEST
 {FILE*f=_wfopen((dataDir()+L"\\req.log").c_str(),L"a");if(f){fprintf(f,"%s %s %s %d %s j%d next%lld\n",std::to_string(GetTickCount64()/1000%10000).c_str(),S(r,"k").c_str(),S(cur,"t").c_str(),(int)N(r,"code",0),S(r,"path").c_str(),(int)st["j"].size(),(long long)nextT-(long long)GetTickCount64());fclose(f);}}
#endif
 if(!loaded)return;int code=(int)N(r,"code",0);string k=S(r,"k");ULONGLONG n=GetTickCount64();json c=cur;cur=json();string t=S(c,"t");
 if(t=="g"){bool bad=code==0||code>=500;if(bad){failN++;nextT=n+min((ULONGLONG)300000,(ULONGLONG)5000<<min(failN-1,(ULONGLONG)6));}else{failN=0;nextT=n;}
  {static ULONGLONG w=0;static int m=0;if(n-w>60000){w=n;m=0;}if(++m>300)nextT=n+300000;} /* never more than this in a minute, whatever goes wrong */auto f=std::move(gcb);gcb=nullptr;if(f)f(code,r);if(loaded)step();return;}
 if(code==0||code>=500||code==401||(code==429&&k!="cmd")){bool was=failN>0;failN++;nextT=n+min((ULONGLONG)300000,(ULONGLONG)5000<<min(failN-1,(ULONGLONG)6));if(t=="card"){lastErr="net";nextT=0;}if(!was||lastErr.size())view();return;}
 bool was=failN>0;failN=0;nextT=n;
 if(k=="sync"&&grp()&&(code==403||has(r,"g"))){if(code==403)r["g"]={{"code",403},{"err",S(r,"err")}};if(B(r["g"],"same",false))G()["at"]=(double)nowMs();else gMerge(r["g"]);if(was)gView();}
 if(k=="sync"&&r.contains("b")){for(auto&x:r["b"]){string id=S(x,"id");auto i=bx().find(id);if(i==bx().end())continue;if(B(x,"out",false)){endBox(id,"out");view();continue;}if(x.contains("cur"))merge(*i,x);}
  for(auto&x:r["j"])for(size_t q=0;q<st["j"].size();q++){auto&y=st["j"][q];if(S(y,"id")!=S(x,"id")||N(x,"st",0)==N(y,"st",0))continue;int s=(int)N(x,"st",0);if(B(y,"in",false)&&(s==4||(s==2&&bx().contains(S(x,"box")))))s=6;y["st"]=s;dirtySt=true;if(s==2){string id=S(x,"box");if(id.size()==32&&!bx().contains(id)){bx()[id]={{"id",id},{"pid",""},{"at",(double)nowMs()},{"K",json::object()},{"e",1},{"a",0},{"r",0},{"cur",0},{"role","mem"},{"fresh",true},{"it",json::object()},{"m",json::array()},{"v",json::array()}};needSync=1;}st["j"].erase(q);}view();break;}
  if(was)view();}
 else if(k=="push"){auto i=bx().find(S(c,"box"));if(i==bx().end())return;auto&b=*i;if(code==200&&r["o"].contains("r")&&r["o"]["r"].size()==c["i"].size()){double top=0;bool conf=false;for(size_t q=0;q<c["i"].size();q++){double v=r["o"]["r"][q].get<double>();auto z=b["it"].find(S(c["i"][q],"key"));if(z==b["it"].end())continue;if(v>0){(*z)["v"]=v;if((*z)["f"]==c["i"][q]["f"])(*z)["d"]=false;top=max(top,v);pingFor(b,S(c["i"][q],"key"),*z);}else conf=true;}bool any=false;for(auto&e:b["it"].items())any|=B(e.value(),"d",false);b["dirty"]=any;dirtySt=true;pushBad=0;if(conf)needSync=1;else if(!any)view();}
  else if(string e=S(r["o"],"err");code==403&&e=="out"){endBox(S(c,"box"),"out");view();}else{needSync=1;b["a"]=0;if(e!="epoch")pushBad++;nextT=n+min((ULONGLONG)300000,(ULONGLONG)1500<<min(pushBad,(ULONGLONG)8));}}
 else{json o=r["o"];string id=S(c,"box"),e=S(o,"err");auto i=bx().find(id);json*b=i==bx().end()?0:&*i;
  if(t=="card"){HWND d=FindWindowW(DASH_CLASS,0);Bin s=un64(S(c,"S")),x;json v;if(code==200&&openS(sha("mas-card"+s),"card",S(o,"c"),x))v=json::parse(x,nullptr,false);if(d){if(v.is_object())sendJson(d,{{"op","_shCard"},{"code",S(c,"S")},{"n",S(v,"n")},{"t",S(v,"t")},{"c",S(v,"c")}});else sendJson(d,{{"op","_shCard"},{"bad",true}});}return;}
  if(code==409&&(e=="epoch"||e=="stale")&&N(c,"try",0)<4&&b){st["q"][0]["try"]=N(c,"try",0)+1;(*b)["a"]=0;needSync=1;return;}
  popQ();if(code==403&&e=="out"&&b){endBox(id,t=="leave"||t=="stop"?0:"out");view();return;}
  if(t=="join"){for(size_t q=0;q<st["j"].size();q++)if(S(st["j"][q],"S")==S(c,"S")){if(code==200)st["j"][q]["st"]=1;else {st["j"][q]["st"]=e=="in"?1:e=="used"?5:4;st["j"][q]["in"]=e=="in";needSync=1;}}}
  else if(t=="leave"||t=="stop"){endBox(id,0);}
  else if(b){if(code!=200&&!(t=="box"&&e=="taken")){lastErr=e.empty()?"oops":e;(*b)["a"]=0;needSync=1;}
   else if(t=="box"){b->erase("new");needSync=1;}else if(t=="inv"){(*b)["v"].push_back({{"id",invId(un64(S(c,"S")))},{"S",S(c,"S")},{"exp",o["exp"]}});HWND d=FindWindowW(DASH_CLASS,0);if(d)sendJson(d,{{"op","_shLink"},{"pid",S(*b,"pid")},{"url",linkOf(S(c,"S"))}});}
   else{if(t=="ans"&&B(c,"ok",false)){string w=S(c["rq"],"who");string key="m:"+w;auto&it=(*b)["it"];if(!it.contains(key)){it[key]={{"v",0},{"f",json::object()}};}if(!it[key]["f"].contains("n")){LONGLONG z=nowMs()-1000;touch(*b,it[key],"n",c["rq"]["n"],z);touch(*b,it[key],"c",c["rq"]["c"],z);}}needSync=1;}}
  dirtySt=true;view();}
 step();}
bool shInit(bool make){if(loaded)return true;wstring f=dataDir()+L"\\sync.bin";HANDLE h=CreateFileW(f.c_str(),GENERIC_READ,7,0,OPEN_EXISTING,0,0);bool file=h!=INVALID_HANDLE_VALUE;if(!file&&!make){bool any=false;for(auto&p:D["projects"])any|=has(p,"sh");if(!any)return false;}
 st=json::object();if(file){DWORD n=GetFileSize(h,0),g=0;Bin b(n,0);if(n)ReadFile(h,&b[0],n,&g,0);CloseHandle(h);if(g==n){json j=json::parse(dpapi(false,b),nullptr,false);if(j.is_object())st=j;}if(st.empty())MoveFileExW(f.c_str(),(f+L".old").c_str(),MOVEFILE_REPLACE_EXISTING);}
 if(!st.contains("box")||!st["box"].is_object())st["box"]=json::object();for(auto k:{"q","j"})if(!st.contains(k)||!st[k].is_array())st[k]=json::array();loaded=true;st["n"]=max(N(st,"n",0),N(D,"shN",0));un=st.contains("un")&&st["un"].is_array()?st["un"]:json::array();for(auto&u:un)u["at"]=0.;
#ifdef MASTEST
 {FILE*f=_wfopen((dataDir()+L"\\req.log").c_str(),L"a");if(f){fprintf(f,"start un %d n %d shN %d %s\n",(int)un.size(),(int)N(st,"n",0),(int)N(D,"shN",-1),un.dump().substr(0,400).c_str());fclose(f);}}
#endif
 if(un.empty()&&N(D,"shN",0)<N(st,"n",0)&&grp()){st["hold"]="restore";dirtySt=true;} /* the data file is older than this: a backup took its place while MAS was closed */if(S(st,"sig").size())setMe();if(grp()){gdt=gDirtyAny();for(auto&e:RR().items())if(e.key()[0]=="k"[0]&&!dev::dead(e.value())){json V=dev::vals(e.value());calFar(e.key().substr(2),V.contains("ev")?V["ev"]:json::array());}}
 // a shared project whose key is not on this device (moved or restored data) becomes a private one; a key whose project was removed is given up
 if(!make){vector<string> lost;for(auto&p:D["projects"])if(has(p,"sh")&&!boxOf(S(p,"id"))){bool w=false;if(st.contains("mv"))for(auto&m:st["mv"].items())w|=S(O(m.value(),"b"),"pid")==S(p,"id");if(!w)lost.push_back(S(p,"id"));}for(auto&x:lost)mutate({{"op","shEnd"},{"id",x}});}
 want=true;shReload();return true;}
