// Google Calendar (or any calendar) by its iCal link: read only. A short-lived thread fetches and reads the file, the notch's own thread keeps the result.
#include "cal.h"
#include "share.h"
#include <winhttp.h>
struct Cal{string url,name,err;double at=0;ULONGLONG next=0;int fail=0;long long base=0;vector<CalEv> ev;};
static std::map<string,Cal> cs;static vector<CalEv> all;static string busyId;static bool dirtyF=false,loaded=false;
static ULONGLONG n64(){return GetTickCount64();}
static long long wall(const SYSTEMTIME&s){return ics::days(s.wYear,s.wMonth,s.wDay)*1440+s.wHour*60+s.wMinute;}
long long calNow(){SYSTEMTIME s;GetLocalTime(&s);return wall(s);}
long long calDayNo(const string&d){return d.size()<10?0:ics::days(atoi(d.c_str()),atoi(d.c_str()+5),atoi(d.c_str()+8));}
// this PC's distance from UTC at a moment (minutes since 1970), by the Windows time zone
static int localOff(long long u){long long d=ics::fdiv(u,1440),t=u-d*1440;int y,m,q;ics::civil(d,y,m,q);if(y<1970)y=1970;SYSTEMTIME a{},b{};a.wYear=(WORD)y;a.wMonth=(WORD)m;a.wDay=(WORD)q;a.wHour=(WORD)(t/60);a.wMinute=(WORD)(t%60);static TIME_ZONE_INFORMATION z;static bool h=false;if(!h){GetTimeZoneInformation(&z);h=true;}return SystemTimeToTzSpecificLocalTime(&z,&a,&b)?(int)(wall(b)-wall(a)):0;}
static json*mineC(const string&id){auto&s=D["settings"];if(!s.contains("cals")||!s["cals"].is_array())return 0;for(auto&c:s["cals"])if(S(c,"id")==id)return &c;return 0;}
string calColor(const string&id){if(id.size()&&id[0]=='@')return id.substr(1);auto*c=mineC(id);string x=c?S(*c,"color"):"";return x.size()==7&&x[0]=='#'?x:"#5fa8ff";}
wstring calTime(long long m){int t=(int)(m-ics::fdiv(m,1440)*1440);return hm12(t)+ampm(t);}
static std::map<string,vector<CalEv>> far_;static int gen=0;
static void merge(){gen++;all.clear();for(auto&c:far_)if(mineC(c.first)&&!cs.count(c.first))for(auto e:c.second){e.cal=c.first;all.push_back(std::move(e));}for(auto&c:cs)if(mineC(c.first))for(auto e:c.second.ev){e.cal=c.first;all.push_back(std::move(e));}std::sort(all.begin(),all.end(),[](const CalEv&a,const CalEv&b){return a.s!=b.s?a.s<b.s:a.all!=b.all?a.all:a.t<b.t;});}
int calGen(){return gen;}bool calKnown(const string&id){return mineC(id)&&(cs.count(id)||far_.count(id));}
json calOut(){json o=json::object();long long a=calNow()-40*1440,b=calNow()+200*1440;for(auto&c:cs)if(mineC(c.first)){json l=json::array();size_t z=0;for(auto&e:c.second.ev)if(e.e>=a&&e.s<b&&z<300000){l.push_back({e.s,e.e,e.all?1:0,e.t,e.l});z+=e.t.size()+e.l.size()+30;}o[c.first]={{"n",c.second.name},{"ev",l}};}return o;}
void calFar(const string&id,const json&ev){vector<CalEv> v;if(ev.is_array())for(auto&e:ev)if(e.is_array()&&e.size()==5&&e[0].is_number()&&e[1].is_number()&&e[3].is_string()&&e[4].is_string()){CalEv x;x.s=e[0].get<long long>();x.e=e[1].get<long long>();x.all=e[2].is_number()&&e[2].get<int>()!=0;x.t=e[3].get<string>();x.l=e[4].get<string>();v.push_back(x);}if(cs.count(id))return;far_[id]=std::move(v);merge();widgetsSync();HWND d=FindWindowW(DASH_CLASS,0);if(d&&loaded)calCmd({{"a","tell"}});}
void calAgain(){if(far_.empty())return;merge();widgetsSync();HWND d=FindWindowW(DASH_CLASS,0);if(d&&loaded)calCmd({{"a","tell"}});}
// ---- the user's own events (D.events). Keep in step with ev.js, where the fields are described
static bool isDay(const string&d){if(d.size()!=10||d[4]!='-'||d[7]!='-')return false;for(int i=0;i<10;i++)if(i!=4&&i!=7&&!isdigit((unsigned char)d[i]))return false;return true;}
static int minOf(const string&t){return atoi(t.c_str())*60+(t.size()>3?atoi(t.c_str()+3):0);}
static bool startsE(const json&e,long long k,long long d0){string u=S(e,"until"),r=S(e,"rep");if(k<d0||(isDay(u)&&k>calDayNo(u)))return false;int y,m,q;ics::civil(k,y,m,q);auto s=e.find("skip");if(s!=e.end()&&s->is_array()){char b[24];snprintf(b,24,"%04d-%02d-%02d",y,m,q);for(auto&x:*s)if(x.is_string()&&x.get<string>()==b)return false;}
 if(r=="day")return true;if(r=="week"){auto w=e.find("wd");if(w==e.end()||!w->is_array()||w->empty())return ics::wday(k)==ics::wday(d0);for(auto&x:*w)if(x.is_number()&&x.get<int>()==ics::wday(k))return true;return false;}
 if(r=="month")return q==min(atoi(S(e,"date").c_str()+8),ics::mdays(y,m));return k==d0;}
static void ownDay(long long d,vector<CalEv>&o){auto i=D.find("events");if(i==D.end()||!i->is_array())return;long long a=d*1440,b=a+1440;for(auto&e:*i){if(!e.is_object()||!isDay(S(e,"date")))continue;long long d0=calDayNo(S(e,"date"));string en=S(e,"end"),f=S(e,"from"),t=S(e,"to"),c=S(e,"color");long long L=isDay(en)?std::clamp<long long>(calDayNo(en)-d0,0,400):0;if(c.size()!=7||c[0]!='#')c="#5fa8ff";
  for(long long k=d-L-(f.empty()?0:1);k<=d;k++)if(startsE(e,k,d0)){CalEv v;v.cal="@"+c;v.t=S(e,"title");v.l=S(e,"place");v.all=f.empty();if(v.all){v.s=k*1440;v.e=v.s+(L+1)*1440;}else{v.s=k*1440+minOf(f);v.e=k*1440+(t.size()?L*1440+minOf(t):L?L*1440+1440:minOf(f));if(v.e<v.s)v.e+=1440;}if(v.s<b&&(v.s>=a||v.e>a))o.push_back(std::move(v));}}}
// the class timetable: lectures inside the term, minus the holidays and the ones called off. Keep in step with lecOn() in tt.js
static void lecDay(long long d,vector<CalEv>&o){auto i=D.find("terms");if(i==D.end()||!i->is_array()||i->empty()||!(*i)[0].is_object())return;const json&t=(*i)[0];string a=S(t,"from"),b=S(t,"to");if(!isDay(a)||!isDay(b))return;int y,m,q;ics::civil(d,y,m,q);char k[24];snprintf(k,24,"%04d-%02d-%02d",y,m,q);string n=k;if(n<a||n>b)return;
 auto l=t.find("hol");if(l!=t.end()&&l->is_array())for(auto&x:*l){string p=S(x,"from"),z=S(x,"to");if(isDay(p)&&n>=p&&n<=(z.empty()?p:z))return;}
 auto u=t.find("subs");if(u==t.end()||!u->is_array())return;string w=std::to_string(ics::wday(d));for(auto&s:*u){if(!s.is_object())continue;const json&x=O(O(s,"days"),w.c_str());string f=S(x,"from"),e=S(x,"to"),c=S(s,"color");if(f.empty()||e.empty())continue;auto g=s.find("skip");bool no=false;if(g!=s.end()&&g->is_array())for(auto&v:*g)no|=v.is_string()&&v.get<string>()==n;if(no)continue;
  CalEv v;v.cal="@"+(c.size()==7&&c[0]=='#'?c:string("#5fa8ff"));v.t=S(s,"name");v.l=S(x,"room");v.s=d*1440+minOf(f);v.e=d*1440+minOf(e);v.lec=true;o.push_back(std::move(v));}}
// the day's events, the followed calendars' and the user's own: all-day ones first, then by time
vector<CalEv> calDay(long long d){vector<CalEv> v;long long a=d*1440,b=a+1440;for(auto&e:all){if(e.s>=b)break;if(e.s>=a||e.e>a)v.push_back(e);}ownDay(d,v);lecDay(d,v);std::stable_sort(v.begin(),v.end(),[](const CalEv&x,const CalEv&y){return x.all!=y.all?x.all:x.s<y.s;});return v;}
static string cnt(int n,const char*one,const char*two,const char*few,const char*many,const char*e,const char*es){string k=std::to_string(n);return g_en?k+" "+(n==1?e:es):n==1?one:n==2?two:k+" "+(n<11?few:many);}
bool dayBrief(long long d,string&t,string&b){int y,m,q;ics::civil(d,y,m,q);char k[24];snprintf(k,24,"%04d-%02d-%02d",y,m,q);string n=k;int L=0,E=0,T=0,left=0;long long at=1440;string first,any;auto put=[&](long long w,const string&x){if(w<at){at=w;first=x;}};
 if(B(cfg("sections"),"calendar",true))for(auto&e:calDay(d)){(e.lec?L:E)++;if(!e.all&&e.s>=d*1440)put(e.s-d*1440,e.t);else if(any.empty())any=e.t;}
 for(auto&x:D["tasks"]){string s=S(x,"status"),h=S(x,"time");if(!openT(x)||s=="hold"||!mineT(x)||waits(x))continue;if(onDay(x,n)){T++;if(h.size()>=4)put(minOf(h),S(x,"title"));else if(any.empty())any=S(x,"title");}else if(s!="doing"){string a=S(x,"today"),u=S(x,"due");left+=(a!=""&&a<n)||(u!=""&&u<n);}}
 if(!L&&!E&&!T)return false;vector<string> p;if(L)p.push_back(cnt(L,"محاضرة","محاضرتين","محاضرات","محاضرة","lecture","lectures"));if(E)p.push_back(cnt(E,"موعد","موعدين","مواعيد","موعد","event","events"));if(T)p.push_back(cnt(T,"مهمة","مهمتين","مهام","مهمة","task","tasks"));t=g_en?"Today: ":"عندك اليوم ";for(size_t i=0;i<p.size();i++)t+=(i?g_en?i+1<p.size()?", ":" and ":" و":"")+p[i];
 auto cu=[](const string&s){wstring w=W(s);return w.size()>60?U(w.substr(0,60))+"…":s;};b=first.size()||at<1440?(g_en?"First: ":"أولها ")+cu(first)+(g_en?" at ":"، ")+U(hm12((int)at)+ampm((int)at)):any.size()?(g_en?"Such as: ":"منها ")+cu(any):"";if(left)b+=(b.empty()?"":" · ")+(g_en?std::to_string(left)+" left from before":"باقي من قبل "+std::to_string(left));return true;}
static wstring file(){return dataDir()+L"\\cal.bin";}
static void save(){dirtyF=false;if(cs.empty()){DeleteFileW(file().c_str());return;}json o=json::object();for(auto&c:cs){json l=json::array();for(auto&e:c.second.ev)l.push_back({e.s,e.e,e.all?1:0,e.t,e.l});o[c.first]={{"u",c.second.url},{"n",c.second.name},{"at",c.second.at},{"b",c.second.base},{"e",l}};}string b=dpapi(true,o.dump(-1,' ',false,json::error_handler_t::replace));if(b.empty())return;wstring t=file()+L".tmp";HANDLE h=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(h==INVALID_HANDLE_VALUE)return;DWORD w=0;bool ok=WriteFile(h,b.data(),(DWORD)b.size(),&w,0)&&w==b.size();CloseHandle(h);if(ok)MoveFileExW(t.c_str(),file().c_str(),MOVEFILE_REPLACE_EXISTING);}
void calInit(){if(loaded)return;loaded=true;HANDLE h=CreateFileW(file().c_str(),GENERIC_READ,7,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return;DWORD n=GetFileSize(h,0),g=0;string b(n,0);if(n)ReadFile(h,&b[0],n,&g,0);CloseHandle(h);json o=g==n?json::parse(dpapi(false,b),nullptr,false):json();if(!o.is_object())return;
 for(auto&x:o.items()){Cal c;c.url=S(x.value(),"u");c.name=S(x.value(),"n");c.at=N(x.value(),"at",0);c.base=(long long)N(x.value(),"b",0);if(x.value().contains("e"))for(auto&e:x.value()["e"])if(e.is_array()&&e.size()==5){CalEv v;v.s=e[0].get<long long>();v.e=e[1].get<long long>();v.all=e[2].get<int>()!=0;v.t=e[3].get<string>();v.l=e[4].get<string>();c.ev.push_back(v);}c.next=n64()+4000;cs[x.key()]=std::move(c);}merge();}
struct Got{string id,name,err;bool ok=false;long long base=0;vector<CalEv> ev;};struct Ask{string id,url;long long base;};
static DWORD WINAPI fetch(void*p){Ask a=*(Ask*)p;delete(Ask*)p;Got*g=new Got;g->id=a.id;g->base=a.base;g->err="net";try{
 string t;int code=0;wstring u=W(a.url);URL_COMPONENTSW c{sizeof c};wchar_t hn[300]=L"",pt[3000]=L"",ex[3000]=L"";c.lpszHostName=hn;c.dwHostNameLength=300;c.lpszUrlPath=pt;c.dwUrlPathLength=3000;c.lpszExtraInfo=ex;c.dwExtraInfoLength=3000;HINTERNET ses=webSession();
 if(ses&&WinHttpCrackUrl(u.c_str(),0,0,&c)){HINTERNET k=WinHttpConnect(ses,hn,c.nPort,0);HINTERNET r=k?WinHttpOpenRequest(k,L"GET",(wstring(pt)+ex).c_str(),0,0,0,c.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0):0;
  if(r){WinHttpSetTimeouts(r,8000,10000,15000,40000);DWORD dc=WINHTTP_DECOMPRESSION_FLAG_ALL;WinHttpSetOption(r,WINHTTP_OPTION_DECOMPRESSION,&dc,sizeof dc);if(WinHttpSendRequest(r,0,0,0,0,0,0)&&WinHttpReceiveResponse(r,0)){DWORD v=0,z=4;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&v,&z,0);code=(int)v;DWORD n=0;while(WinHttpQueryDataAvailable(r,&n)&&n){size_t o=t.size();if(o+n>25000000){code=-1;break;}t.resize(o+n);DWORD q=0;if(!WinHttpReadData(r,&t[o],n,&q)){code=0;break;}t.resize(o+q);}}WinHttpCloseHandle(r);}if(k)WinHttpCloseHandle(k);}
 if(code==-1)g->err="big";else if(code==200){if(ics::parse(t,(a.base-190)*1440,(a.base+400)*1440,localOff,g->ev,&g->name)){g->ok=true;g->err.clear();}else g->err="html";}else if(code>=400&&code<500&&code!=429&&code!=407)g->err="gone";}catch(...){g->ok=false;g->err="html";}
 if(!PostMessageW(g_isl,WM_CAL,0,(LPARAM)g))delete g;return 0;}
static void tell(){HWND d=FindWindowW(DASH_CLASS,0);if(!d)return;json l=json::array(),s=json::object();for(auto&e:all)l.push_back({e.cal,e.s,e.e,e.all?1:0,e.t,e.l});for(auto&c:cs)s[c.first]={{"at",c.second.at},{"err",c.second.err},{"n",c.second.ev.size()},{"name",c.second.name},{"busy",busyId==c.first}};for(auto&c:far_)if(!cs.count(c.first))s[c.first]={{"far",true},{"n",c.second.size()},{"at",0},{"err",""}};sendJson(d,{{"op","_cal"},{"ev",l},{"st",s}});}
static void start(const string&id){Cal&c=cs[id];busyId=id;HANDLE h=CreateThread(0,0,fetch,new Ask{id,c.url,ics::fdiv(calNow(),1440)},0,0);if(h)CloseHandle(h);else busyId.clear();}
void calDone(void*p){Got*g=(Got*)p;busyId.clear();auto i=cs.find(g->id);if(i!=cs.end()){Cal&c=i->second;SYSTEMTIME s;GetSystemTime(&s);
  if(g->ok){bool same=c.ev.size()==g->ev.size()&&c.name==g->name&&c.base==g->base;for(size_t k=0;same&&k<c.ev.size();k++){auto&a=c.ev[k];auto&b=g->ev[k];same=a.s==b.s&&a.e==b.e&&a.t==b.t&&a.l==b.l;}c.at=(double)wall(s)*60000;c.err.clear();c.fail=0;c.name=g->name;c.base=g->base;c.next=n64()+900000;if(!same){c.ev=std::move(g->ev);save();}}
  else{c.err=g->err;c.fail++;c.next=n64()+(g->err=="net"?min(900000ull,60000ull<<min(c.fail-1,4)):3600000ull);}
  merge();widgetsSync();if(!mineC(g->id)){HWND d=FindWindowW(DASH_CLASS,0);if(d)sendJson(d,{{"op","_calAdd"},{"id",g->id},{"ok",g->ok},{"name",g->name},{"err",g->err},{"n",c.ev.size()}});if(!g->ok){cs.erase(i);save();}}tell();}delete g;}
void calCmd(const json&j){string a=S(j,"a"),id=S(j,"id");calInit();HWND d=FindWindowW(DASH_CLASS,0);
 if(a=="add"){string u=S(j,"url");if(u.rfind("webcal://",0)==0)u="https://"+u.substr(9);bool ok=u.rfind("https://",0)==0;
#ifdef MASTEST
  ok|=u.rfind("http://127.",0)==0;
#endif
  for(char c:u)ok&=c>32;if(!ok||u.size()>2500||id.empty()){if(d)sendJson(d,{{"op","_calAdd"},{"id",id},{"ok",false},{"err","link"}});return;}for(auto&c:cs)if(c.second.url==u&&c.first!=id&&mineC(c.first)){if(d)sendJson(d,{{"op","_calAdd"},{"id",id},{"ok",false},{"err","dup"}});return;}
  if(mineC(id)){cs[id].url=u;cs[id].next=0;cs[id].err.clear();}else{Cal c;c.url=u;cs[id]=c;}return;}
 if(a=="del"){cs.erase(id);save();merge();widgetsSync();tell();return;}
 if(a=="tell"){tell();return;}
 if(a=="now")for(auto&c:cs)c.second.next=0;
 if(a=="view"){double now=0;SYSTEMTIME s;GetSystemTime(&s);now=(double)wall(s)*60000;for(auto&c:cs)if(c.second.err.empty()&&now-c.second.at>180000)c.second.next=0;}
 merge();tell();}
void calTick(){if(!loaded||g_ending)return;ULONGLONG n=n64();if(busyId.empty())for(auto&c:cs)if(n>=c.second.next){c.second.next=n+900000;start(c.first);if(!c.second.at||!mineC(c.first))tell();break;}
 static int k=0;if(++k%5)return;static string lastC;string q=O(D,"settings").contains("cals")?D["settings"]["cals"].dump():"";if(q!=lastC){lastC=q;merge();widgetsSync();}
 // once before, by the time he chose, and once when it starts. A lecture only before: by then he is in the room
 int before=max(0,(int)N(O(D,"settings"),"calMin",10));if(!B(cfg("sections"),"calendar",true))return;long long now=calNow(),d0=ics::fdiv(now,1440);static std::set<string> done;vector<CalEv> l=calDay(d0);if(now+before>=(d0+1)*1440)for(auto&e:calDay(d0+1))l.push_back(e);
 for(auto&e:l){if(e.all||e.s<now||e.s>now+before)continue;bool on=e.s==now;if(on&&e.lec)continue;string key=(on?"=":"")+e.cal+std::to_string(e.s)+e.t;if(!done.insert(key).second)continue;calAlert(e,(int)(e.s-now));}}
