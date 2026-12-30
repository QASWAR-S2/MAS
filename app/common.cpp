#include <set>
#include "common.h"
#include <bcrypt.h>
#include "media.h"
#include "hijri.h"
#include "qdate.hpp"
#include "share.h"
#include <taskschd.h>
HINSTANCE g_inst;bool g_en=false;json D;HWND g_isl;
wstring W(const string&s){if(s.empty())return L"";int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),0,0);wstring r(n,0);MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),&r[0],n);return r;}
string U(const wstring&s){if(s.empty())return "";int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),0,0,0,0);string r(n,0);WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),&r[0],n,0,0);return r;}
string S(const json&o,const char*k,const char*d){if(!o.is_object())return d;auto i=o.find(k);return i!=o.end()&&i->is_string()?i->get<string>():string(d);}
double N(const json&o,const char*k,double d){if(!o.is_object())return d;auto i=o.find(k);if(i==o.end())return d;if(i->is_number())return i->get<double>();if(i->is_string()){try{return std::stod(i->get<string>());}catch(...){}}return d;}
bool B(const json&o,const char*k,bool d){if(!o.is_object())return d;auto i=o.find(k);return i!=o.end()&&i->is_boolean()?i->get<bool>():d;}
static const json EMPTY=json::object();
const json&O(const json&o,const char*k){if(!o.is_object())return EMPTY;auto i=o.find(k);return i!=o.end()&&i->is_object()?*i:EMPTY;}
const json&cfg(const char*s){return O(O(D,"settings"),s);}
static string fmtDay(const SYSTEMTIME&t){char b[40];snprintf(b,40,"%04d-%02d-%02d",t.wYear,t.wMonth,t.wDay);return b;}
string dayStr(int off){SYSTEMTIME t;GetLocalTime(&t);if(off){FILETIME f;SystemTimeToFileTime(&t,&f);ULONGLONG v=((ULONGLONG)f.dwHighDateTime<<32|f.dwLowDateTime)+off*864000000000LL;f.dwHighDateTime=v>>32;f.dwLowDateTime=(DWORD)v;FileTimeToSystemTime(&f,&t);}return fmtDay(t);}
int weekday(){SYSTEMTIME t;GetLocalTime(&t);return t.wDayOfWeek;}
string newId(){static int c=0;FILETIME f;GetSystemTimeAsFileTime(&f);char b[40];snprintf(b,40,"n%lx%lx%x",(unsigned long)f.dwHighDateTime,(unsigned long)f.dwLowDateTime,c++);return b;}
wstring dataDir(){static wstring d;if(d.empty()){wchar_t p[MAX_PATH];SHGetFolderPathW(0,CSIDL_LOCAL_APPDATA,0,0,p);d=wstring(p)+L"\\MAS";CreateDirectoryW(d.c_str(),0);}return d;}
static bool readAll(const wstring&p,string&o){HANDLE h=CreateFileW(p.c_str(),GENERIC_READ,7,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return false;DWORD n=GetFileSize(h,0),r=0;o.resize(n);bool k=!n||ReadFile(h,&o[0],n,&r,0);CloseHandle(h);return k&&r==n;}
static void shape(json&d){
 for(auto k:{"goals","projects","tasks","habits","pages","events","terms","shortcuts","focusLog","widgets","trash"})if(!d.contains(k)||!d[k].is_array())d[k]=json::array();
 for(auto k:{"settings","usage","appCat"})if(!d.contains(k)||!d[k].is_object())d[k]=json::object();
 auto&s=d["settings"];for(auto k:{"notch","dhikr","sounds","sections","ev","padj","quotes"})if(!s.contains(k)||!s[k].is_object())s[k]=json::object();
 if(!s["dhikr"].contains("list")||!s["dhikr"]["list"].is_array())s["dhikr"]["list"]={"سُبْحَانَ اللَّهِ وَبِحَمْدِهِ","سُبْحَانَ اللَّهِ الْعَظِيمِ","أَسْتَغْفِرُ اللَّهَ وَأَتُوبُ إِلَيْهِ","لَا إِلَهَ إِلَّا اللَّهُ","الْحَمْدُ لِلَّهِ","لَا حَوْلَ وَلَا قُوَّةَ إِلَّا بِاللَّهِ","اللَّهُمَّ صَلِّ وَسَلِّمْ عَلَى نَبِيِّنَا مُحَمَّدٍ","اللَّهُ أَكْبَرُ","سُبْحَانَ اللَّهِ وَبِحَمْدِهِ، سُبْحَانَ اللَّهِ الْعَظِيمِ"};
}
static json tryFile(const wstring&p){string s;if(!readAll(p,s))return json();auto j=json::parse(s,nullptr,false);return j.is_object()&&j.contains("tasks")?j:json();}
json loadData(bool*first){
 wstring b=dataDir(),f=b+L"\\data.json";DWORD a=GetFileAttributesW(f.c_str());if(first)*first=a==INVALID_FILE_ATTRIBUTES;
 json d=tryFile(f);
 if(d.is_null()&&a!=INVALID_FILE_ATTRIBUTES)CopyFileW(f.c_str(),(b+L"\\data.broken.json").c_str(),FALSE);
 if(d.is_null()&&a!=INVALID_FILE_ATTRIBUTES){wstring src=b+L"\\data.prev.json";d=tryFile(src);if(d.is_null()){WIN32_FIND_DATAW w;wstring best;HANDLE h=FindFirstFileW((b+L"\\backups\\MAS-*.json").c_str(),&w);if(h!=INVALID_HANDLE_VALUE){do best=max(best,wstring(w.cFileName));while(FindNextFileW(h,&w));FindClose(h);}if(best.size()){src=b+L"\\backups\\"+best;d=tryFile(src);}}if(!d.is_null())CopyFileW(src.c_str(),f.c_str(),FALSE);}
 if(d.is_null())d=tryFile(b+L"\\data.prev.json");if(d.is_null())d=json::object();shape(d);return d;
}
bool saveData(const json&d){
 wstring b=dataDir(),f=b+L"\\data.json",t=b+L"\\data.tmp";string s=d.dump(-1,' ',false,json::error_handler_t::replace);
 HANDLE h=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(h==INVALID_HANDLE_VALUE)return false;DWORD w=0;bool ok=WriteFile(h,s.data(),(DWORD)s.size(),&w,0)&&w==s.size();FlushFileBuffers(h);CloseHandle(h);if(!ok)return false;
 if(GetFileAttributesW(f.c_str())!=INVALID_FILE_ATTRIBUTES){
  wstring bd=W(S(O(d,"settings"),"backupDir"));if(bd.empty()||GetFileAttributesW(bd.c_str())==INVALID_FILE_ATTRIBUTES){bd=b+L"\\backups";CreateDirectoryW(bd.c_str(),0);}
  wstring day=bd+L"\\MAS-"+W(dayStr())+L".json";if(GetFileAttributesW(day.c_str())==INVALID_FILE_ATTRIBUTES){CopyFileW(f.c_str(),day.c_str(),TRUE);
   vector<wstring> v;WIN32_FIND_DATAW fd;HANDLE q=FindFirstFileW((bd+L"\\MAS-????-??-??.json").c_str(),&fd);if(q!=INVALID_HANDLE_VALUE){do v.push_back(fd.cFileName);while(FindNextFileW(q,&fd));FindClose(q);}std::sort(v.begin(),v.end());for(size_t i=0;i+30<v.size();i++)DeleteFileW((bd+L"\\"+v[i]).c_str());}
  CopyFileW(f.c_str(),(b+L"\\data.prev.json").c_str(),FALSE);}
 return MoveFileExW(t.c_str(),f.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
json*findBy(json&a,const string&id){if(id.empty())return 0;for(auto&x:a)if(S(x,"id")==id)return &x;return 0;}
double habitVal(const json&h){return N(O(h,"log"),dayStr().c_str(),0);}
bool habitDue(const json&h,int wd){if(B(h,"paused",false))return false;auto i=h.find("days");if(i==h.end()||!i->is_array()||i->empty())return true;for(auto&x:*i)if(x.is_number()&&x.get<int>()==wd)return true;return false;}
static double target(const json&h){return S(h,"type")=="bool"||S(h,"type")==""?1:max(1.,N(h,"target",1));}
static void hlog(json&h,double v){if(!h.contains("log")||!h["log"].is_object())h["log"]=json::object();h["log"][dayStr()]=max(0.,v);}
static void plog(json&d,const string&pid,const string&txt){if(auto*p=findBy(d["projects"],pid)){if(!p->contains("log")||!(*p)["log"].is_array())(*p)["log"]=json::array();(*p)["log"].push_back({{"d",dayStr()},{"x",txt}});if((*p)["log"].size()>60)(*p)["log"].erase((*p)["log"].begin());}}
double unixNow(){FILETIME f;GetSystemTimeAsFileTime(&f);return(double)((LONGLONG)(((ULONGLONG)f.dwHighDateTime<<32|f.dwLowDateTime)/10000)-11644473600000LL);}
// an open task: not finished, not cancelled, not a proposal
bool openT(const json&t){string s=S(t,"status");return s!="done"&&s!="off"&&!B(t,"prop",false);}
int subsLeft(const string&id){int n=0;if(id!="")for(auto&t:D["tasks"])n+=S(t,"parent")==id&&openT(t);return n;}
static bool shared(const json&t);
// same as setSt() in a1.js
static void toState(json&d,json&t,const string&s,double at,const string&why){string w0=S(t,"status");bool was=w0=="done";if(w0==s)return;if(s=="done"&&needs(t)&&S(O(t,"rv"),"s")!="ok")return;if(was||s=="off")t.erase("rv");
 string me=S(O(d,"me"),"id");if((s=="done"||s=="doing")&&me!=""&&S(t,"who")==""&&!B(t,"prop",false)&&shared(t)){auto*p=findBy(d["tasks"],S(t,"parent"));if(!p||S(*p,"who")==""){t["who"]=me;t["by"]=me;t["ack"]="ok";t.erase("no");}}
 t["status"]=s;t["stAt"]=at;if(s=="doing")t["wk"]=at;if(why.size())t["why"]=why;else t.erase("why");if(s=="done")t["doneAt"]=dayStr();else t.erase("doneAt");
 if(s=="done"||was)if(auto*h=findBy(d["habits"],S(t,"habit")))if(S(*h,"type")!="time"){double v=N(O(*h,"log"),dayStr().c_str(),0);hlog(*h,was?v-1:(S(*h,"type")=="num"?v+1:1));}
 if(s=="done")plog(d,S(t,"project"),"done:"+S(t,"title"));}
void applyOp(json&d,const json&o){
 string k=S(o,"op");
 if(k=="toggle"){if(auto*t=findBy(d["tasks"],S(o,"id")))toState(d,*t,S(*t,"status")=="done"?"todo":"done",N(o,"at",0),"");}
 else if(k=="state"){if(auto*t=findBy(d["tasks"],S(o,"id")))toState(d,*t,S(o,"s"),N(o,"at",0),S(o,"why"));}
 else if(k=="add"){json t=O(o,"task");t["status"]="todo";t["at"]=dayStr();d["tasks"].insert(d["tasks"].begin(),t);}
 else if(k=="event")d["events"].push_back(O(o,"event"));
 else if(k=="habit"){if(auto*h=findBy(d["habits"],S(o,"id"))){double v=N(O(*h,"log"),dayStr().c_str(),0);if(o.contains("set"))v=N(o,"set",0);else v+=N(o,"delta",0);hlog(*h,v);}}
 else if(k=="focusDone"){double m=N(o,"min",0);d["focusLog"].push_back({{"date",dayStr()},{"min",m},{"task",S(o,"task")},{"habit",S(o,"habit")},{"at",S(o,"from")}});if(auto*t=findBy(d["tasks"],S(o,"task"))){(*t)["spent"]=N(*t,"spent",0)+m;(*t)["wk"]=N(o,"at",0);}
   string hid=S(o,"habit");if(hid.empty())if(auto*t=findBy(d["tasks"],S(o,"task")))hid=S(*t,"habit");if(auto*h=findBy(d["habits"],hid))if(S(*h,"type")=="time")hlog(*h,N(O(*h,"log"),dayStr().c_str(),0)+m);}
 else if(k=="patchTask"){if(auto*t=findBy(d["tasks"],S(o,"id")))for(auto&e:O(o,"patch").items())(*t)[e.key()]=e.value();}
 else if(k=="set"){json*p=&d["settings"];string q=S(o,"key");size_t i;while((i=q.find('.'))!=string::npos){string a=q.substr(0,i);if(!p->contains(a)||!(*p)[a].is_object())(*p)[a]=json::object();p=&(*p)[a];q=q.substr(i+1);}(*p)[q]=o.contains("val")?o["val"]:json();}
 else if(k=="note"){string id=newId();d["pages"].push_back({{"id",id},{"title",S(o,"title")},{"at",dayStr()},{"blocks",json::array({{{"id",id+"b"},{"t","text"},{"x",""}}})}});}
 else if(k=="usage"){auto&u=d["usage"];string t=dayStr();if(!u.contains(t))u[t]=json::object();for(auto&e:O(o,"apps").items())u[t][e.key()]=N(u[t],e.key().c_str(),0)+e.value().get<double>();while(u.size()>370)u.erase(u.begin());}
 else if(k=="shApply")shApply(d,o);else if(k=="dvApply")dvApply(d,o);else if(k=="shEnd")shEnd(d,S(o,"id"));
 else if(k=="widget"){if(auto*w=findBy(d["widgets"],S(o,"id"))){if(B(o,"del",false)){string id=S(o,"id");auto&a=d["widgets"];for(size_t i=0;i<a.size();i++)if(S(a[i],"id")==id){a.erase(i);break;}}else for(auto&e:O(o,"patch").items())(*w)[e.key()]=e.value();}}
}
bool mutate(json op){{string k=S(op,"op");if((k=="toggle"||k=="state"||k=="focusDone")&&!op.contains("at"))op["at"]=unixNow();}applyOp(D,op);shLocal();HWND h=FindWindowW(DASH_CLASS,0);if(h&&sendJson(h,op))return true;json f=loadData();applyOp(f,op);saveData(f);D=std::move(f);return false;}
// same rule as mineT() in sh.js: a task without `who` in a project that is not shared is always mine
bool mineT(const json&t){if(B(t,"prop",false))return false;string w=S(t,"who");if(w==""&&S(t,"today")==""&&S(t,"parent")!=""&&shared(t))if(auto*q=findBy(D["tasks"],S(t,"parent")))if(S(*q,"who")!="")return mineT(*q);if(w!="")return w==S(O(D,"me"),"id")&&S(t,"ack")!="wait";if(S(t,"today")!="")return true;string p=S(t,"project");if(p=="")return true;auto*q=findBy(D["projects"],p);return !q||!q->contains("sh");}
static bool shared(const json&t){string p=S(t,"project");if(p=="")return false;auto*q=findBy(D["projects"],p);return q&&q->contains("sh");}
bool needs(const json&t){string w=S(t,"who"),b=S(t,"by");if(!B(t,"need",false)||w==""||b==""||w==b||!shared(t))return false;auto*q=findBy(D["projects"],S(t,"project"));const json&s=(*q)["sh"];if(!s.is_object()||!s.contains("mem"))return false;for(auto&m:s["mem"]){string i=S(m,"id"),r=S(m,"role");if(i!=w&&(i==b||r=="mgr"||r=="dep"))return true;}return false;}
bool waits(const json&t){return S(O(t,"rv"),"s")=="wait"&&openT(t)&&needs(t);}
bool deliver(const string&id){auto*t=findBy(D["tasks"],id);if(t&&S(*t,"status")!="done"&&subsLeft(id)){launchDash("fin:"+id);return true;}if(!t||S(*t,"status")=="done"||!needs(*t)||S(O(*t,"rv"),"s")=="ok")return false;string me=S(O(D,"me"),"id");if(S(*t,"who")==me&&!waits(*t)&&t->contains("out")&&(*t)["out"].size()){FILETIME f;GetSystemTimeAsFileTime(&f);double at=(double)((LONGLONG)(((ULONGLONG)f.dwHighDateTime<<32|f.dwLowDateTime)/10000)-11644473600000LL);mutate({{"op","patchTask"},{"id",id},{"patch",{{"rv",{{"s","wait"},{"id",me},{"at",at}}}}}});sound("task");toastEv(L_(L"راحت للاعتماد",L"Sent for approval"));}else launchDash("task:"+id);return true;}
string projColor(const json&t){string p=S(t,"project");auto*q=p==""?0:findBy(D["projects"],p);if(!q)return"";string c=S(*q,"color");for(int n=0;c.empty()&&n<1;n++){auto*g=findBy(D["goals"],S(*q,"goal"));for(int k=0;g&&k<50;k++){auto*u=S(*g,"parent")==""?0:findBy(D["goals"],S(*g,"parent"));if(!u)break;g=u;}if(g)c=S(*g,"color");}return c.size()==7&&c[0]=='#'?c:"#8b7bff";}
string descOf(const json&t){wstring s,d=W(S(t,"desc"));bool g=false;for(wchar_t c:d){if(c==L' '||c==L'\t'||c==L'\r'||c==L'\n'){g=s.size()>0;continue;}if(g)s+=L' ';g=false;s+=c;}return U(s.size()>80?s.substr(0,80)+L"…":s);}
wstring projName(const json&t){string p=S(t,"project");auto*q=p==""?0:findBy(D["projects"],p);return q?W(S(*q,"title")):L"";}
// ---- attached files: MAS keeps its own copy, so it still opens when the original is moved or the net is off. The copy is read-only: an edit in it would not reach the others
wstring filesDir(){static wstring d;if(d.empty()){d=dataDir()+L"\\Files";CreateDirectoryW(d.c_str(),0);}return d;}
bool hexId(const string&s){if(s.size()!=32)return false;for(char c:s)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;return true;}
wstring safeName(const string&n){wstring s;for(wchar_t c:W(n)){if(c<32||(c>=0x200e&&c<=0x200f)||(c>=0x202a&&c<=0x202e)||(c>=0x2066&&c<=0x2069))continue;s+=wcschr(L"<>:\"/\\|?*",c)?L'_':c;}while(s.size()&&(s.back()==L'.'||s.back()==L' '))s.pop_back();while(s.size()&&s[0]==L' ')s.erase(0,1);
 size_t p=s.rfind(L'.');wstring e=p!=wstring::npos&&s.size()-p<=12?s.substr(p):L"",b=s.substr(0,s.size()-e.size());if(b.size()>100)b.resize(100);wstring u=b.substr(0,b.find(L'.'));for(auto r:{L"CON",L"PRN",L"AUX",L"NUL"})if(!_wcsicmp(u.c_str(),r))b=L"_"+b;if(u.size()==4&&(!_wcsnicmp(u.c_str(),L"COM",3)||!_wcsnicmp(u.c_str(),L"LPT",3)))b=L"_"+b;return b.empty()&&e.empty()?wstring(L"file"):b+e;}
wstring filePath(const string&id,const string&name){return hexId(id)?filesDir()+L"\\"+W(id)+L"\\"+safeName(name):L"";}
// copies a chosen file in and gives it a name and key of its own; "big" when it is over the limit
json stageFile(const wstring&path){json r={{"title",U(path.substr(path.find_last_of(L'\\')+1))},{"target",U(path)}};WIN32_FILE_ATTRIBUTE_DATA a;if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a)||a.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){r["bad"]=true;return r;}ULONGLONG z=(ULONGLONG)a.nFileSizeHigh<<32|a.nFileSizeLow;r["z"]=(double)z;if(z>FILE_MAX){r["big"]=true;return r;}
 BYTE k[48];if(BCryptGenRandom(0,k,48,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0){r["bad"]=true;return r;}static const char*H="0123456789abcdef",*A="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";string id,key;for(int i=0;i<16;i++){id+=H[k[i]>>4];id+=H[k[i]&15];}for(int i=16;i<46;i+=3){unsigned v=k[i]<<16|k[i+1]<<8|k[i+2];for(int s=18;s>=0;s-=6)key+=A[v>>s&63];}{unsigned v=k[46]<<16|k[47]<<8;for(int s=18;s>0;s-=6)key+=A[v>>s&63];}
 wstring f=filePath(id,S(r,"title"));CreateDirectoryW((filesDir()+L"\\"+W(id)).c_str(),0);if(!CopyFileW(path.c_str(),f.c_str(),FALSE)){r["bad"]=true;return r;}SetFileAttributesW(f.c_str(),FILE_ATTRIBUTE_READONLY);r["id"]=id;r["k"]=key;return r;}
bool onDay(const json&t,const string&n){string a=S(t,"today"),b=S(t,"due"),c=S(t,"start");return a==n||b==n||(c!=""&&b!=""&&c<=n&&b>=n);}
static int lateBy(const json&t,const string&n){string m=S(t,"time");if(m.size()<4||(S(t,"due")!=n&&S(t,"today")!=n&&S(t,"start")!=n))return -1;int h=0,q=0;if(sscanf(m.c_str(),"%d:%d",&h,&q)!=2)return -1;SYSTEMTIME s;GetLocalTime(&s);return s.wHour*60+s.wMinute-h*60-q;}
// the place of a task in the day: 0 its hour has come, 1 in progress, 2 today, 3 left from before, 4 done today, -1 not there. Keep in step with grpOf() in st.js
int dayGrp(const json&t){if(!mineT(t)||waits(t))return -1;string s=S(t,"status"),n=dayStr();if(s=="hold"||s=="off")return -1;if(s=="done")return S(t,"doneAt")==n?4:-1;if(s=="doing")return 1;if(onDay(t,n)){int k=lateBy(t,n);return k>=0&&k<60?0:2;}string a=S(t,"today"),b=S(t,"due");return(a!=""&&a<n)||(b!=""&&b<n)?3:-1;}
bool isToday(const json&t){return dayGrp(t)>=0;}
vector<json> todayTasks(){struct R{int g;double w,p;string t,d;const json*j;};vector<R> r;string n=dayStr();for(auto&t:D["tasks"]){int g=dayGrp(t);if(g<0)continue;string h=S(t,"time"),a=S(t,"today"),b=S(t,"due"),d=b!=""&&b<n?b:"";if(a!=""&&a<n&&a>d)d=a;r.push_back({g,max(N(t,"wk",0),N(t,"stAt",0)),N(t,"prio",0),h==""?"99":h,d,&t});}
 std::stable_sort(r.begin(),r.end(),[](const R&a,const R&b){if(a.g!=b.g)return a.g<b.g;if(a.g==1)return a.w>b.w;if(a.g==3)return a.p!=b.p?a.p>b.p:a.d<b.d;return a.t!=b.t?a.t<b.t:a.p>b.p;});vector<json> v;for(auto&x:r)v.push_back(*x.j);return v;}
// progress of a project by the size of its tasks; subtasks share the size of their parent. Same as wprog() in st.js
double projProg(const string&id){vector<const json*> q;std::set<string> ids;for(auto&t:D["tasks"])if(S(t,"project")==id&&S(t,"status")!="off"&&!B(t,"prop",false)){q.push_back(&t);ids.insert(S(t,"id"));}
 std::function<double(const string&,bool,int)> sum=[&](const string&p,bool top,int dep){double a=0,b=0;for(auto*t:q){string u=S(*t,"parent");if(top?ids.count(u)>0:u!=p)continue;double w=N(*t,"sz",2);if(w<=0)w=2;b+=w;a+=w*(S(*t,"status")=="done"?1:dep<8?sum(S(*t,"id"),false,dep+1):0);}return b>0?a/b:0.;};return sum("",true,0);}
wstring minsTx(int m){return m>=60?std::to_wstring(m/60)+(g_en?L"h":L" س")+(m%60?L" "+std::to_wstring(m%60)+(g_en?L"m":L" د"):L""):std::to_wstring(m)+L_(L" د",L" min");}
wstring exePath(){wchar_t p[MAX_PATH];GetModuleFileNameW(0,p,MAX_PATH);return p;} wstring exeDir(){wstring p=exePath();return p.substr(0,p.find_last_of(L'\\')+1);}
static const wchar_t*RUN=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
// Starting with Windows. The Run list is worked through late and slowly after sign-in, so MAS asks the task scheduler for a start right at
// sign-in (this account only, no administrator rights) and keeps the Run list as the way out when the scheduler says no.
template<class F>static bool withTasks(F f){HRESULT ci=CoInitializeEx(0,COINIT_APARTMENTTHREADED);bool r=false;{ITaskService*s=0;ITaskFolder*d=0;VARIANT v;VariantInit(&v);if(SUCCEEDED(CoCreateInstance(__uuidof(TaskScheduler),0,CLSCTX_INPROC_SERVER,__uuidof(ITaskService),(void**)&s))&&s){if(SUCCEEDED(s->Connect(v,v,v,v))){BSTR b=SysAllocString(L"\\");if(SUCCEEDED(s->GetFolder(b,&d))&&d){r=f(s,d);d->Release();}SysFreeString(b);}s->Release();}}if(SUCCEEDED(ci))CoUninitialize();return r;}
static const wchar_t*TASK=L"MAS";
static wstring userName(){wchar_t b[300];DWORD n=300;typedef BOOLEAN(WINAPI*G)(int,LPWSTR,PULONG);G g=(G)(void*)GetProcAddress(LoadLibraryW(L"secur32.dll"),"GetUserNameExW");ULONG m=300;if(g&&g(2,b,&m))return b;return GetUserNameW(b,&n)?wstring(b):L"";}
static wstring xmlEsc(const wstring&s){wstring r;for(wchar_t c:s)if(c==L'&')r+=L"&amp;";else if(c==L'<')r+=L"&lt;";else if(c==L'>')r+=L"&gt;";else r+=c;return r;}
static bool taskGet(wstring*cmd){return withTasks([&](ITaskService*,ITaskFolder*d){IRegisteredTask*t=0;BSTR n=SysAllocString(TASK);HRESULT h=d->GetTask(n,&t);SysFreeString(n);if(FAILED(h)||!t)return false;VARIANT_BOOL on=VARIANT_FALSE;t->get_Enabled(&on);if(cmd){BSTR x=0;if(SUCCEEDED(t->get_Xml(&x))&&x){wstring w=x;size_t a=w.find(L"<Command>"),b=w.find(L"</Command>");if(a!=wstring::npos&&b!=wstring::npos)*cmd=w.substr(a+9,b-a-9);SysFreeString(x);}}t->Release();return on==VARIANT_TRUE;});}
static bool taskSet(bool on){return withTasks([&](ITaskService*,ITaskFolder*d){BSTR n=SysAllocString(TASK);if(!on){HRESULT h=d->DeleteTask(n,0);SysFreeString(n);return SUCCEEDED(h);}wstring u=xmlEsc(userName());
  wstring x=L"<?xml version=\"1.0\" encoding=\"UTF-16\"?><Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\"><RegistrationInfo><Author>MAS</Author><Description>Starts MAS when you sign in. Turn it off inside MAS.</Description></RegistrationInfo><Triggers><LogonTrigger><Enabled>true</Enabled><UserId>"+u+L"</UserId></LogonTrigger></Triggers><Principals><Principal id=\"A\"><UserId>"+u+L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>LeastPrivilege</RunLevel></Principal></Principals><Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy><DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries><AllowHardTerminate>true</AllowHardTerminate><StartWhenAvailable>false</StartWhenAvailable><IdleSettings><StopOnIdleEnd>false</StopOnIdleEnd><RestartOnIdle>false</RestartOnIdle></IdleSettings><AllowStartOnDemand>true</AllowStartOnDemand><Enabled>true</Enabled><Hidden>false</Hidden><ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Priority>4</Priority></Settings><Actions Context=\"A\"><Exec><Command>"+xmlEsc(exePath())+L"</Command><Arguments>--startup --task</Arguments></Exec></Actions></Task>";
  BSTR b=SysAllocString(x.c_str());VARIANT v;VariantInit(&v);IRegisteredTask*t=0;HRESULT h=d->RegisterTask(n,b,6/*create or update*/,v,v,(TASK_LOGON_TYPE)3/*interactive token*/,v,&t);SysFreeString(n);SysFreeString(b);if(t)t->Release();return SUCCEEDED(h);});}
static bool runOn(){return RegGetValueW(HKEY_CURRENT_USER,RUN,APP,RRF_RT_REG_SZ,0,0,0)==ERROR_SUCCESS;}
bool startupOn(){return runOn()||taskGet(0);}
// ---- files the assistant made: a folder of their own, a new name when the name is taken, and the newest sixty stay
static wstring madeDir(){static wstring d;if(d.empty()){d=dataDir()+L"\\Made";CreateDirectoryW(d.c_str(),0);}return d;}
wstring madePath(const string&name){wstring n=safeName(name);size_t p=n.rfind(L'.');if(p==wstring::npos||!p)return L"";for(auto e:{L".pdf",L".docx",L".xlsx",L".pptx"})if(n.compare(p,wstring::npos,e)==0)return madeDir()+L"\\"+n;return L"";}
bool openMade(const string&name){wstring f=madePath(name);if(f.empty()||GetFileAttributesW(f.c_str())==INVALID_FILE_ATTRIBUTES)return false;openTarget(f);return true;}
string saveMade(const string&name,const string&b){wstring f=madePath(name);if(f.empty()||b.empty()||b.size()>60000000)return"";size_t p=f.rfind(L'.');wstring s=f.substr(0,p),e=f.substr(p);HANDLE h=INVALID_HANDLE_VALUE;for(int i=1;i<200&&h==INVALID_HANDLE_VALUE;i++){f=i<2?s+e:s+L" ("+std::to_wstring(i)+L")"+e;h=CreateFileW(f.c_str(),GENERIC_WRITE,0,0,CREATE_NEW,0,0);if(h==INVALID_HANDLE_VALUE&&GetLastError()!=ERROR_FILE_EXISTS)return"";}if(h==INVALID_HANDLE_VALUE)return"";
 DWORD w=0;bool ok=WriteFile(h,b.data(),(DWORD)b.size(),&w,0)&&w==b.size();CloseHandle(h);if(!ok){DeleteFileW(f.c_str());return"";}
 vector<std::pair<ULONGLONG,wstring>> l;WIN32_FIND_DATAW d;HANDLE g=FindFirstFileW((madeDir()+L"\\*").c_str(),&d);if(g!=INVALID_HANDLE_VALUE){do if(!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))l.push_back({(ULONGLONG)d.ftLastWriteTime.dwHighDateTime<<32|d.ftLastWriteTime.dwLowDateTime,madeDir()+L"\\"+d.cFileName});while(FindNextFileW(g,&d));FindClose(g);}std::sort(l.rbegin(),l.rend());for(size_t i=60;i<l.size();i++)DeleteFileW(l[i].second.c_str());
 return U(f.substr(f.find_last_of(L'\\')+1));}
void setStartup(bool on){if(!on){taskSet(false);RegDeleteKeyValueW(HKEY_CURRENT_USER,RUN,APP);return;}wstring at;if((taskGet(&at)&&at==xmlEsc(exePath()))||taskSet(true)){RegDeleteKeyValueW(HKEY_CURRENT_USER,RUN,APP);return;}{wstring v=L"\""+exePath()+L"\" --startup";RegSetKeyValueW(HKEY_CURRENT_USER,RUN,APP,REG_SZ,v.c_str(),(DWORD)(v.size()+1)*2);}}
bool g_ending=false;bool winEnding(){return g_ending||GetSystemMetrics(SM_SHUTTINGDOWN)!=0;}
bool sendJson(HWND to,const json&j){if(!to)return false;string s=j.dump(-1,' ',false,json::error_handler_t::replace);COPYDATASTRUCT c{1,(DWORD)s.size(),(void*)s.data()};DWORD_PTR r=0;return SendMessageTimeoutW(to,WM_COPYDATA,0,(LPARAM)&c,SMTO_ABORTIFHUNG,1500,&r)&&r;}
void openTarget(const wstring&t0){wstring t=t0;if(t.empty())return;
#ifdef MASTEST
 {wchar_t o[MAX_PATH];if(GetEnvironmentVariableW(L"MAS_OPENED",o,MAX_PATH)){if(FILE*h=_wfopen(o,L"ab")){string u=U(t)+"\n";fwrite(u.data(),1,u.size(),h);fclose(h);}return;}}
#endif
 bool path=(t.size()>2&&t[1]==L':')||t[0]==L'\\'||t.find(L"://")!=wstring::npos;
 if(!path&&t.find(L'.')!=wstring::npos&&t.find(L' ')==wstring::npos&&!(t.size()>4&&_wcsicmp(t.c_str()+t.size()-4,L".exe")==0))t=L"https://"+t;
 if((INT_PTR)ShellExecuteW(0,L"open",t.c_str(),0,0,SW_SHOWNORMAL)<=32)MessageBoxW(0,(wstring(L_(L"ما قدرت أفتح:\n",L"Couldn't open:\n"))+t0).c_str(),L_(L"ماس",L"MAS"),MB_OK|MB_ICONWARNING|(g_en?0:MB_RTLREADING|MB_RIGHT));}
void launchDash(const string&go){HWND h=FindWindowW(DASH_CLASS,0);AllowSetForegroundWindow(ASFW_ANY);if(h){PostMessageW(h,WM_FRONT,0,0);if(!go.empty())sendJson(h,{{"op","_go"},{"to",go}});return;}wstring a=L"--app";if(!go.empty())a+=L" --go="+W(go);ShellExecuteW(0,L"open",exePath().c_str(),a.c_str(),0,SW_SHOWNORMAL);}
// ---- prayer: Umm al-Qura, computed locally
const wchar_t*P_AR[6]={L"الفجر",L"الشروق",L"الظهر",L"العصر",L"المغرب",L"العشاء"};const wchar_t*P_EN[6]={L"Fajr",L"Sunrise",L"Dhuhr",L"Asr",L"Maghrib",L"Isha"};
static LONGLONG saudiDays(int*min,int*sec){FILETIME f;GetSystemTimeAsFileTime(&f);LONGLONG s=(((LONGLONG)f.dwHighDateTime<<32|f.dwLowDateTime)/10000000LL)-11644473600LL+10800;if(min)*min=(int)(s%86400/60);if(sec)*sec=(int)(s%60);return s/86400;}
int saudiMin(int*sec){int m;saudiDays(&m,sec);return m;}
static const struct{const char*n,*e;double a,b;}CT[]={
#include "cities.inc"
};
static const auto&ctNow(){string c=S(O(D,"settings"),"city");for(auto&x:CT)if(c==x.n)return x;for(auto&x:CT)if(!strcmp(x.n,"بريدة"))return x;return CT[0];}
wstring cityName(){auto&c=ctNow();return W(g_en?c.e:c.n);}
Pray prayFor(int off){
 LONGLONG day=saudiDays(0,0)+off;Pray p{};int i=0;while(i+1<HJ_N&&HJ[i+1]<=day)i++;p.hd=(int)(day-HJ[i])+1;int k=HJ_M-1+i;p.hy=HJ_Y+k/12;p.hm=k%12;
 auto&ct=ctNow();double la=ct.a,lo=ct.b;
 double R=M_PI/180,n=day+.375+2440587.5-2451545,g=(357.529+.98560028*n)*R,q=280.459+.98564736*n,l=(q+1.915*sin(g)+.02*sin(2*g))*R,e=(23.439-3.6e-7*n)*R,ra=atan2(cos(e)*sin(l),cos(l))/R/15,de=asin(sin(e)*sin(l)),eq=fmod(fmod(q/15-ra,24)+36,24)-12,noon=15-lo/15-eq,f=la*R;
 auto T=[&](double a){return acos((-sin(a*R)-sin(f)*sin(de))/(cos(f)*cos(de)))/R/15;};double as=-atan(1/(1+tan(fabs(f-de))))/R,mg=noon+T(.833);
 double t[6]={noon-T(18.5),noon-T(.833),noon,noon+T(as),mg,mg+(p.hm==8?2.:1.5)};static const char*K[6]={"fajr","sunrise","dhuhr","asr","maghrib","isha"};const json&a=cfg("padj");
 for(int j=0;j<6;j++)p.t[j]=(int)lround(t[j]*60)+(int)std::clamp(N(a,K[j],0),-20.,20.);return p;}
NextP nextPray(){int m=saudiMin();Pray p=prayFor(0);for(int i=0;i<6;i++)if(i!=1&&p.t[i]>m)return{i,p.t[i],p.t[i]-m,false};Pray q=prayFor(1);return{0,q.t[0],q.t[0]+1440-m,true};}
static bool h24(){return B(O(D,"settings"),"h24",true);}
const wchar_t*ampm(int m){return h24()?L"":m/60%24<12?L_(L" ص",L" AM"):L_(L" م",L" PM");}
wstring hm12(int m){wchar_t b[20];int h=m/60%24;if(h24()){swprintf(b,20,L"%02d:%02d",h,m%60);return b;}swprintf(b,20,L"%d:%02d",h%12?h%12:12,m%60);return b;}
const wchar_t*HM_AR[12]={L"محرم",L"صفر",L"ربيع الأول",L"ربيع الآخر",L"جمادى الأولى",L"جمادى الآخرة",L"رجب",L"شعبان",L"رمضان",L"شوال",L"ذو القعدة",L"ذو الحجة"};
static const wchar_t*HM_EN[12]={L"Muharram",L"Safar",L"Rabi I",L"Rabi II",L"Jumada I",L"Jumada II",L"Rajab",L"Shaban",L"Ramadan",L"Shawwal",L"Dhul Qadah",L"Dhul Hijjah"};
wstring hijriText(){Pray p=prayFor(0);return std::to_wstring(p.hd)+L" "+(g_en?HM_EN:HM_AR)[p.hm]+L" "+std::to_wstring(p.hy);}
wstring gregText(bool wd){static const wchar_t*A[]={L"يناير",L"فبراير",L"مارس",L"أبريل",L"مايو",L"يونيو",L"يوليو",L"أغسطس",L"سبتمبر",L"أكتوبر",L"نوفمبر",L"ديسمبر"},*E[]={L"January",L"February",L"March",L"April",L"May",L"June",L"July",L"August",L"September",L"October",L"November",L"December"},*WA[]={L"الأحد",L"الاثنين",L"الثلاثاء",L"الأربعاء",L"الخميس",L"الجمعة",L"السبت"},*WE[]={L"Sunday",L"Monday",L"Tuesday",L"Wednesday",L"Thursday",L"Friday",L"Saturday"};SYSTEMTIME s;GetLocalTime(&s);return(wd?wstring((g_en?WE:WA)[s.wDayOfWeek])+(g_en?L", ":L" "):L"")+std::to_wstring(s.wDay)+L" "+(g_en?E:A)[s.wMonth-1];}
// ---- command line
static wstring nz(wstring s){for(auto&c:s){if(c==L'أ'||c==L'إ'||c==L'آ')c=L'ا';else if(c==L'ة')c=L'ه';else if(c==L'ى')c=L'ي';else if(c>=0x660&&c<=0x669)c=L'0'+c-0x660;else c=towlower(c);}return s;}
static bool calc(const wstring&q,double&out){string s;for(wchar_t c:nz(q)){if(c==L' '||c==L','||c==L'=')continue;if(c==0xD7)c='*';if(c==0xF7)c='/';if(c>126)return false;s+=(char)c;}
 bool op=false,dg=false;for(char c:s){if(!strchr("0123456789.+-*/()%",c))return false;if(isdigit(c))dg=true;else if(dg&&strchr("+-*/%",c))op=true;}if(!op)return false;size_t i=0;bool bad=false;int dep=0;
 std::function<double()> e,t,f;f=[&]()->double{if(++dep>200){bad=true;return 0;}if(i<s.size()&&s[i]=='-'){i++;return -f();}double v=0;if(i<s.size()&&s[i]=='('){i++;v=e();if(i>=s.size()||s[i]!=')')bad=true;else i++;}else{size_t j=i;while(j<s.size()&&(isdigit(s[j])||s[j]=='.'))j++;if(j==i){bad=true;return 0;}v=atof(s.substr(i,j-i).c_str());i=j;}while(i<s.size()&&s[i]=='%'){v/=100;i++;}return v;};
 t=[&]{double v=f();while(!bad&&i<s.size()&&(s[i]=='*'||s[i]=='/')){char c=s[i++];double b=f();v=c=='*'?v*b:v/b;}return v;};e=[&]{double v=t();while(!bad&&i<s.size()&&(s[i]=='+'||s[i]=='-')){char c=s[i++];double b=t();v=c=='+'?v+b:v-b;}return v;};
 out=e();return !bad&&i==s.size()&&std::isfinite(out);}
static vector<wstring> split(const wstring&s){vector<wstring> v;wstring c;for(wchar_t x:s)if(iswspace(x)){if(!c.empty())v.push_back(c);c.clear();}else c+=x;if(!c.empty())v.push_back(c);return v;}
static wstring dz(wstring s){wstring r;for(wchar_t c:s)if(!((c>=0x64B&&c<=0x65F)||c==0x670||c==0x640))r+=c;r=nz(r);while(!r.empty()&&wcschr(L"،,.؛؟?",r.back()))r.pop_back();return r;}
static long long todayNo(){SYSTEMTIME t;GetLocalTime(&t);return qd::dn(t.wYear,t.wMonth,t.wDay);}
// the line before Enter: the day in full unless it is today or tomorrow, both calendars when it was written in Hijri. qSay() in qd.js
static wstring dayFull(long long d,long long today){static const wchar_t*A[]={L"يناير",L"فبراير",L"مارس",L"أبريل",L"مايو",L"يونيو",L"يوليو",L"أغسطس",L"سبتمبر",L"أكتوبر",L"نوفمبر",L"ديسمبر"},*E[]={L"January",L"February",L"March",L"April",L"May",L"June",L"July",L"August",L"September",L"October",L"November",L"December"},*WA[]={L"الأحد",L"الاثنين",L"الثلاثاء",L"الأربعاء",L"الخميس",L"الجمعة",L"السبت"},*WE[]={L"Sunday",L"Monday",L"Tuesday",L"Wednesday",L"Thursday",L"Friday",L"Saturday"};
 int y,m,q,y0,a,b;qd::cv(d,y,m,q);qd::cv(today,y0,a,b);int w=(int)(((d+4)%7+7)%7);wstring n=std::to_wstring(q);return(g_en?wstring(WE[w])+L" "+E[m-1]+L" "+n:wstring(WA[w])+L" "+n+L" "+A[m-1])+(y!=y0?L" "+std::to_wstring(y):L"");}
static json parseTask(const wstring&q,wstring&when,bool ev=false){auto w=split(q);vector<wstring> z;for(auto&x:w)z.push_back(dz(x));long long n0=todayNo();auto r=qd::read(z,n0,ev);
 wstring t;for(size_t i=0;i<w.size();i++)if(!r.drop[i])t+=(t.empty()?L"":L" ")+w[i];if(t.empty())t=q;auto ds=[](long long d){int y,m,k;qd::cv(d,y,m,k);char b[24];snprintf(b,24,"%04d-%02d-%02d",y,m,k);return string(b);};
 json k={{"id",newId()},{"title",U(t)},{"prio",r.pr}};if(r.has)k["due"]=ds(r.day);else if(r.time.empty())k["today"]=dayStr();if(!r.time.empty()){k["time"]=r.time;if(!r.has)k["due"]=dayStr();}
 long long f=r.has?r.day-n0:0;when=r.hm?std::to_wstring(r.hd)+L" "+(g_en?HM_EN:HM_AR)[r.hm-1]+(g_en?L", ":L"، ")+dayFull(r.day,n0):f==0?wstring(L_(L"اليوم",L"Today")):f==1?wstring(L_(L"بكرة",L"Tomorrow")):dayFull(r.day,n0);
 if(!r.time.empty()){int h=atoi(r.time.c_str());when+=(f>1||f<0||r.hm?wstring(g_en?L", ":L"، "):wstring(L" "))+hm12(h*60+atoi(r.time.c_str()+3))+ampm(h*60);}return k;}
// "موعد أسنان بكرة 4 العصر": an event of an hour, or all day without a time. Same rule as parseEv() in ev.js
static bool isEvQ(const vector<wstring>&w){if(w.size()<2||!B(cfg("sections"),"calendar",true))return false;wstring z=nz(w[0]);return z==L"موعد"||z==L"event"||z==L"appointment";}
static Cmd evCmd(const wstring&q){wstring when;json t=parseTask(q,when,true);string d=S(t,"due"),f=S(t,"time");json e={{"id",newId()},{"title",S(t,"title")},{"date",d.empty()?dayStr():d},{"color","#5fa8ff"}};if(f.size()){int m=(atoi(f.c_str())*60+atoi(f.c_str()+3)+60)%1440;char b[16];snprintf(b,16,"%02d:%02d",m/60,m%60);e["from"]=f;e["to"]=b;}return{9,W(S(t,"title")),wstring(L_(L"موعد، ",L"New event, "))+when,e};}
vector<Cmd> parseCmd(const wstring&q0){
 vector<Cmd> r;auto w=split(q0);static const struct{const char*k;const wchar_t*a,*e;}SX[]={{"tasks",L"المهام",L"Tasks"},{"calendar",L"التقويم",L"Calendar"},{"projects",L"المشاريع",L"Projects"},{"pages",L"الصفحات",L"Pages"},{"habits",L"العادات",L"Habits"},{"focus",L"التركيز",L"Focus"},{"prayer",L"الصلاة والأذكار",L"Prayer & dhikr"},{"analytics",L"الإحصائيات",L"Analytics"},{"widgets",L"الويدجتس",L"Widgets"},{"settings",L"الإعدادات",L"Settings"},{"trash",L"المحذوفات",L"Trash"}};auto sect=[&](int i){r.push_back({4,L_(SX[i].a,SX[i].e),L_(L"قسم",L"Section"),{{"go",SX[i].k}}});};
 if(w.empty()){int n=(int)N(O(D,"settings"),"focusMin",25);r.push_back({1,(g_en?L"Focus for "+std::to_wstring(n)+L" min":L"ابدأ تركيز "+std::to_wstring(n)+L" دقيقة"),L_(L"مؤقت",L"Timer"),{{"min",n}}});sect(0);sect(1);sect(9);return r;}wstring q,z=nz(w[0]);for(auto&x:w)q+=(q.empty()?L"":L" ")+x;double v;
 if(calc(q,v)){wchar_t b[60];swprintf(b,60,L"%.10g",v);r.push_back({3,b,L_(L"اضغط وانسخ",L"Enter to copy"),{}});return r;}
 auto rest=[&]{wstring s;for(size_t i=1;i<w.size();i++)s+=(s.empty()?L"":L" ")+w[i];return s;};
 if(z==L"تركيز"||z==L"ركز"||z==L"focus"){int n=w.size()>1?_wtoi(nz(w[1]).c_str()):0;if(n<1)n=(int)N(O(D,"settings"),"focusMin",25);n=std::clamp(n,1,240);r.push_back({1,(g_en?L"Focus for "+std::to_wstring(n)+L" min":L"ابدأ تركيز "+std::to_wstring(n)+L" دقيقة"),L_(L"مؤقت",L"Timer"),{{"min",n}}});if(w.size()<=2)return r;}
 if((z==L"صوت"||z==L"الصوت"||z==L"volume")&&w.size()>1){int n=std::clamp(_wtoi(nz(w[1]).c_str()),0,100);r.push_back({6,(g_en?L"Volume ":L"الصوت ")+std::to_wstring(n)+L"%",L_(L"صوت",L"Sound"),{{"v",n}}});return r;}
 if(z==L"جولات"||z==L"جوله"||z==L"rounds"){auto&c=cfg("rounds");int n=w.size()>1?_wtoi(nz(w[1]).c_str()):0;if(n<2)n=(int)N(c,"n",4);n=std::clamp(n,2,12);int m=(int)N(c,"w",25);wstring x=std::to_wstring(n)+L" × "+std::to_wstring(m);r.push_back({8,(g_en?L"Start rounds "+x:L"ابدأ جولات "+x),L_(L"مؤقت",L"Timer"),{{"n",n}}});if(w.size()<=2)return r;}
 if(nz(q)==L"عدم الازعاج"||nz(q)==L"ازعاج"||nz(q)==L"وضع التركيز"||nz(q)==L"dnd"||nz(q)==L"do not disturb"){bool on=B(cfg("notch"),"dnd",false);r.push_back({7,on?L_(L"طفّ عدم الإزعاج",L"Turn off do not disturb"):L_(L"شغّل عدم الإزعاج",L"Turn on do not disturb"),L_(L"إشعارات",L"Notifications"),{{"on",!on}}});return r;}
 if((z==L"ملاحظه"||z==L"note")&&w.size()>1){r.push_back({2,rest(),L_(L"ملاحظة",L"Note"),{}});return r;}
 bool ex=(z==L"مهمه"||z==L"task")&&w.size()>1;wstring key=nz(q);
 if(!ex&&key.size()>1){auto add=[&](const char*arr,const char*type,const wchar_t*lab){int n=0;for(auto&x:D[arr])if(n<2&&nz(W(S(x,"title"))).find(key)!=wstring::npos){r.push_back({4,W(S(x,"title")),lab,{{"go",string(type)+":"+S(x,"id")}}});n++;}};
  int n=0;for(int i=0;i<11&&n<2;i++)if(nz(L_(SX[i].a,SX[i].e)).find(key)!=wstring::npos&&(i<2||i>8||B(cfg("sections"),SX[i].k,true))){sect(i);n++;}n=0;for(auto&x:D["shortcuts"])if(n<2&&nz(W(S(x,"title"))).find(key)!=wstring::npos){r.push_back({5,W(S(x,"title")),L_(L"افتح",L"Open"),{{"target",S(x,"target")}}});n++;}
  add("projects","project",L_(L"مشروع",L"Project"));add("pages","page",L_(L"صفحة",L"Page"));add("tasks","task",L_(L"مهمة",L"Task"));if(B(cfg("sections"),"calendar",true))add("events","event",L_(L"موعد",L"Event"));add("habits","habit",L_(L"عادة",L"Habit"));if(r.size()>3)r.erase(r.begin()+3,r.end());}
 wstring when;json t=parseTask(ex?rest():q,when);Cmd c{0,W(S(t,"title")),wstring(L_(L"مهمة، ",L"New task, "))+when,t};
 if(ex||t.contains("due")||w.size()>1)r.insert(r.begin(),c);else r.push_back(c);if(!ex&&isEvQ(w))r.insert(r.begin(),evCmd(z==L"event"?rest():q));if(r.size()>4){Cmd k=r.back();r.resize(4);}return r;}
// ---- sounds: tiny synthesised tones, no files
void sound(const char*n,bool force){const json&s=cfg("sounds");if(!force&&(!B(s,"on",true)||!B(s,n,true)))return;struct Nt{float f,t,d,v;};vector<Nt> a;string k=n;
 if(k=="task")a={{880,0,.10f,.5f},{1318,.07f,.22f,.5f}};else if(k=="habit")a={{659,0,.1f,.5f},{988,.08f,.24f,.45f}};else if(k=="focusStart")a={{523,0,.16f,.5f},{784,.1f,.3f,.4f}};else if(k=="focusEnd")a={{784,0,.25f,.5f},{659,.18f,.25f,.5f},{1046,.36f,.6f,.5f}};else if(k=="level")a={{523,0,.14f,.5f},{659,.1f,.14f,.5f},{784,.2f,.14f,.5f},{1046,.3f,.6f,.5f}};else a={{740,0,.07f,.32f},{1110,.035f,.11f,.3f}};for(auto&x:a)x.t+=.09f;
 float T=0;for(auto&x:a)T=max(T,x.t+x.d);const int R=44100;int cnt=(int)((T+.05f)*R);static vector<BYTE> buf;PlaySoundW(0,0,0);buf.assign(44+cnt*2,0);DWORD*h=(DWORD*)buf.data();memcpy(&h[0],"RIFF",4);h[1]=36+cnt*2;memcpy(&h[2],"WAVEfmt ",8);h[4]=16;((WORD*)h)[10]=1;((WORD*)h)[11]=1;h[6]=R;h[7]=R*2;((WORD*)h)[16]=2;((WORD*)h)[17]=16;memcpy(&h[9],"data",4);h[10]=cnt*2;short*o=(short*)(buf.data()+44);
 for(int i=0;i<cnt;i++){float t=i/(float)R,v=0;for(auto&x:a){float u=t-x.t;if(u>=0&&u<x.d){float en=min(1.f,u*180)*powf(1-u/x.d,2.2f);v+=x.v*en*(sinf(2*(float)M_PI*x.f*u)+.22f*sinf(4*(float)M_PI*x.f*u));}}o[i]=(short)(std::clamp(v*.85f,-1.f,1.f)*32000);}
 PlaySoundW((LPCWSTR)buf.data(),0,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);}
// ---- focus engine
#ifdef MASTEST
static const ULONGLONG MM=getenv("MASFAST")?atoi(getenv("MASFAST")):60000;
#else
static const ULONGLONG MM=60000;
#endif
FocusS fx;json fxJson(){return{{"op","_fx"},{"on",fx.on},{"brk",fx.brk},{"paused",fx.paused},{"left",(double)fxLeft()},{"open",fx.open},{"min",fx.min},{"task",fx.task},{"habit",fx.habit},{"wait",fx.wait},{"rn",fx.rn},{"ri",fx.ri},{"lm",fx.lm}};}
void fxPush(){HWND h=FindWindowW(DASH_CLASS,0);if(h)sendJson(h,fxJson());}
ULONGLONG fxLeft(){if(!fx.on)return 0;if(fx.paused)return fx.left;ULONGLONG n=GetTickCount64();if(fx.open)return n>fx.end?n-fx.end:0;return fx.end>n?fx.end-n:0;} double fxProg(){return fx.on&&fx.open?fmod((double)fxLeft(),3600000.)/3600000.:fx.on?1-(double)fxLeft()/(fx.min*(double)MM):0;}
// work on a task has begun, so it is in progress
static void fxTake(){if(fx.brk)return;auto*t=findBy(D["tasks"],fx.task);if(!t)return;string s=S(*t,"status"),w=S(*t,"who"),me=S(O(D,"me"),"id");if((s=="todo"||s=="hold")&&(w==""||w==me)&&!waits(*t))mutate({{"op","state"},{"id",fx.task},{"s","doing"}});}
static string clockAgo(int m){SYSTEMTIME s;GetLocalTime(&s);int k=((s.wHour*60+s.wMinute-m)%1440+1440)%1440;char b[8];snprintf(b,8,"%02d:%02d",k/60,k%60);return b;}
void fxStart(int m,const string&t,const string&h,bool b){fx=FocusS{};fx.on=true;fx.brk=b;fx.min=std::clamp(m,1,240);fx.end=GetTickCount64()+fx.min*MM;fx.task=t;fx.habit=h;if(!b)sound("focusStart");fxPush();fxTake();}
// an open session counts up until it is stopped; `end` is the moment it would have started without its pauses
void fxOpen(const string&t){fx=FocusS{};fx.on=fx.open=true;fx.min=60;fx.end=GetTickCount64();fx.task=t;sound("focusStart");fxPush();fxTake();}
static void fxPart(bool brk,int m){fx.on=true;fx.brk=brk;fx.paused=fx.wait=false;fx.min=std::clamp(m,1,240);fx.end=GetTickCount64()+fx.min*MM;}
void fxRounds(int n,int w,int b,int l,const string&t,const string&h){fx=FocusS{};fx.rn=std::clamp(n,2,12);fx.ri=1;fx.wm=std::clamp(w,1,240);fx.bm=std::clamp(b,1,120);fx.lm=std::clamp(l,0,120);fx.task=t;fx.habit=h;fxPart(false,fx.wm);sound("focusStart");fxPush();fxTake();}
// the time is up: 0 all finished, 1 a break has begun, 2 the next round is ready and waits
int fxTurn(){int r=0;bool b=fx.brk;int m=fx.min;string t=fx.task,h=fx.habit;if(!fx.rn)fx.on=false;else if(!b&&(fx.ri<fx.rn||fx.lm)){fxPart(true,fx.ri<fx.rn?fx.bm:fx.lm);r=1;}else if(b&&fx.ri<fx.rn){fx.ri++;fx.brk=false;fx.min=fx.wm;fx.left=fx.wm*MM;fx.paused=fx.wait=true;r=2;}else fx.on=false;
 if(!b)mutate({{"op","focusDone"},{"min",m},{"task",t},{"habit",h},{"from",clockAgo(m)}});fxPush();return r;}
void fxSkip(){if(!fx.on||!fx.brk)return;if(!fx.rn||fx.ri>=fx.rn)fx.on=false;else{fx.ri++;fxPart(false,fx.wm);sound("focusStart");}fxPush();}
void fxMore(int m){if(!fx.on||!fx.brk||fx.min+m>240)return;fx.min+=m;if(fx.paused)fx.left+=m*MM;else fx.end+=m*MM;fxPush();}
void fxPause(){if(!fx.on)return;if(fx.paused)fx.end=fx.open?GetTickCount64()-fx.left:GetTickCount64()+fx.left;else fx.left=fxLeft();fx.paused=!fx.paused;if(fx.wait){fx.wait=false;sound("focusStart");}fxPush();}
void fxStop(){if(!fx.on)return;int m=(int)((fx.open?fxLeft():fx.min*MM-fxLeft())/MM);bool b=fx.brk;string t=fx.task,h=fx.habit;fx.on=false;if(m>=1&&!b)mutate({{"op","focusDone"},{"min",m},{"task",t},{"habit",h},{"from",clockAgo(m)}});fxPush();}
wstring mmss(ULONGLONG ms){int s=(int)((ms+999)/1000);wchar_t b[24];if(s>=3600)swprintf(b,24,L"%d:%02d:%02d",s/3600,s/60%60,s%60);else swprintf(b,24,L"%d:%02d",s/60,s%60);return b;}
// writes where it broke (module and offsets, no data) and brings the notch back by itself
static ULONGLONG g_born;static LONG WINAPI onCrash(EXCEPTION_POINTERS*e){static LONG once=0;if(InterlockedExchange(&once,1))return EXCEPTION_CONTINUE_SEARCH;static char b[3000];int l=0;auto where=[&](void*ad){HMODULE m=0;wchar_t n[MAX_PATH]=L"?";if(GetModuleHandleExW(6,(LPCWSTR)ad,&m)&&m)GetModuleFileNameW(m,n,MAX_PATH);const wchar_t*q=wcsrchr(n,L'\\');l+=snprintf(b+l,2900-l," %ls+%llx",q?q+1:n,(unsigned long long)((char*)ad-(char*)m));return m!=0;};
 SYSTEMTIME s;GetLocalTime(&s);auto*r=e->ExceptionRecord;l=snprintf(b,2900,"%04d-%02d-%02d %02d:%02d:%02d code %08lx kind %llx addr %llx thread %lu up %llus at",s.wYear,s.wMonth,s.wDay,s.wHour,s.wMinute,s.wSecond,r->ExceptionCode,r->NumberParameters?(unsigned long long)r->ExceptionInformation[0]:0,r->NumberParameters>1?(unsigned long long)r->ExceptionInformation[1]:0,GetCurrentThreadId(),(GetTickCount64()-g_born)/1000);where(r->ExceptionAddress);l+=snprintf(b+l,2900-l," | stack");
 ULONG_PTR*sp=(ULONG_PTR*)e->ContextRecord->Rsp;MEMORY_BASIC_INFORMATION mi;if(VirtualQuery(sp,&mi,sizeof mi)){ULONG_PTR*en=(ULONG_PTR*)((char*)mi.BaseAddress+mi.RegionSize);int k=0;for(;sp<en&&k<28&&l<2700;sp++){HMODULE m=0;MEMORY_BASIC_INFORMATION x;if(*sp>0x10000&&VirtualQuery((void*)*sp,&x,sizeof x)&&x.Type==MEM_IMAGE&&(x.Protect&0xF0)&&GetModuleHandleExW(6,(LPCWSTR)*sp,&m)&&m){where((void*)*sp);k++;}}}
 l+=snprintf(b+l,2990-l," (%ls)\r\n",GetCommandLineW());HANDLE h=CreateFileW((dataDir()+L"\\crash.txt").c_str(),FILE_APPEND_DATA,3,0,OPEN_ALWAYS,0,0);DWORD w;if(h!=INVALID_HANDLE_VALUE){WriteFile(h,b,(DWORD)min(l,2999),&w,0);CloseHandle(h);}
 if(!winEnding()&&g_isl&&GetTickCount64()-g_born>8000){wstring cl=L"\""+exePath()+L"\" --startup --wait";STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};if(CreateProcessW(exePath().c_str(),&cl[0],0,0,FALSE,0,0,0,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}ExitProcess(3);}
 return EXCEPTION_CONTINUE_SEARCH;}
// how long after sign-in each part appeared, kept for the last starts only (times, nothing else)
static ULONGLONG ftMs(const FILETIME&f){return((ULONGLONG)f.dwHighDateTime<<32|f.dwLowDateTime)/10000;}
void bootLog(const char*what){static string line;static int n=0;FILETIME now,c,x,y,z;GetSystemTimeAsFileTime(&now);char b[120];if(!n++){SYSTEMTIME s;GetLocalTime(&s);long sh=-1;DWORD p=0;GetWindowThreadProcessId(GetShellWindow(),&p);if(HANDLE h=p?OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,0,p):0){if(GetProcessTimes(h,&c,&x,&y,&z))sh=(long)(ftMs(now)-ftMs(c));CloseHandle(h);}GetProcessTimes(GetCurrentProcess(),&c,&x,&y,&z);snprintf(b,120,"%04d-%02d-%02d %02d:%02d:%02d %s desktop+%ld own+%ld",s.wYear,s.wMonth,s.wDay,s.wHour,s.wMinute,s.wSecond,wcsstr(GetCommandLineW(),L"--task")?"task":wcsstr(GetCommandLineW(),L"--startup")?"run":"hand",sh,(long)(ftMs(now)-ftMs(c)));line=b;}
 GetProcessTimes(GetCurrentProcess(),&c,&x,&y,&z);snprintf(b,120," %s %ld",what,(long)(ftMs(now)-ftMs(c)));line+=b;if(strcmp(what,"all"))return;wstring f=dataDir()+L"\\start-log.txt";string old;HANDLE h=CreateFileW(f.c_str(),GENERIC_READ|GENERIC_WRITE,3,0,OPEN_ALWAYS,0,0);if(h==INVALID_HANDLE_VALUE)return;DWORD k=GetFileSize(h,0),g=0;if(k&&k<20000){old.resize(k);ReadFile(h,&old[0],k,&g,0);old.resize(g);}old+=line+"\r\n";int rows=0;for(size_t i=old.size();i-->0;)if(old[i]=='\n'&&++rows==13){old=old.substr(i+1);break;}SetFilePointer(h,0,0,FILE_BEGIN);WriteFile(h,old.data(),(DWORD)old.size(),&g,0);SetEndOfFile(h);CloseHandle(h);}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR c,int){
 g_inst=h;wstring a=c?c:L"";OleInitialize(0);
 if(a.find(L"--forget")!=wstring::npos){taskSet(false);return noteSetup(false);}if(a.find(L"--untrust")!=wstring::npos)return noteTrust(false);if(a.find(L"--trust")!=wstring::npos)return noteTrust(true);
 if(a.find(L"--quit")!=wstring::npos){for(auto k:{DASH_CLASS,ISLAND_CLASS}){HWND w=FindWindowW(k,0);if(w){DWORD_PTR r;SendMessageTimeoutW(w,WM_CLOSE,0,0,SMTO_ABORTIFHUNG,3000,&r);}}Sleep(400);return 0;}
 g_born=GetTickCount64();SetUnhandledExceptionFilter(onCrash);
 if(a.find(L"--wait")!=wstring::npos)Sleep(1200);
 {size_t i=a.find(L"--pick=");if(i!=wstring::npos)return runPick(U(a.substr(i+7)));}
 {size_t i=a.find(L"mas://join/");if(i!=wstring::npos){string k;for(wchar_t x:a.substr(i+11,40)){if(!(iswalnum(x)&&x<128)&&x!=L'-'&&x!=L'_')break;k+=(char)x;}if(k.size()!=22)return 0;if(!FindWindowW(ISLAND_CLASS,0)){ShellExecuteW(0,L"open",exePath().c_str(),L"--startup",0,SW_SHOWNORMAL);for(int j=0;j<50&&!FindWindowW(ISLAND_CLASS,0);j++)Sleep(100);}launchDash("join:"+k);return 0;}}
 if(a.find(L"--app")!=wstring::npos){string go;size_t i=a.find(L"--go=");if(i!=wstring::npos)go=U(a.substr(i+5));HANDLE m=CreateMutexW(0,TRUE,L"MASDashMutex");if(GetLastError()==ERROR_ALREADY_EXISTS){if(a.find(L"--engine")!=wstring::npos)return 0;for(int k=0;k<20;k++){if(FindWindowW(DASH_CLASS,0)){launchDash(go);break;}Sleep(100);}return 0;}int r=runDash(go);CloseHandle(m);return r;}
 bool st=a.find(L"--startup")!=wstring::npos;HANDLE m=CreateMutexW(0,TRUE,L"MASIslandMutex");if(GetLastError()==ERROR_ALREADY_EXISTS){if(!st)launchDash();return 0;}int r=runBackground(!st);CloseHandle(m);return r;}
// ---------------------------------------------------------------- the four colours of the identity (the same table is SK in br.js)
static string themeName(const json&s){string t=S(s,"theme","navy");if(N(s,"ui",0)<3){if(t=="dark")t="navy";else if(t=="light")t="ice";}if(t=="system"){DWORD li=1,z=4;RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,0,&li,&z);t=li?S(s,"thL","ice"):S(s,"thD","navy");}return t;}
bool themeDark(const json&s){string t=themeName(s);return !(t=="light"||t=="ivory"||t=="ice");}
wstring themeIcon(const json&s){string t=themeName(s);return t=="black"||t=="dark"?L"black":t=="ivory"||t=="light"?L"ivory":t=="ice"?L"ice":L"navy";}
DWORD themeBg(const json&s){string t=themeName(s);return t=="black"?RGB(5,5,6):t=="ivory"?RGB(234,233,229):t=="ice"?RGB(225,232,243):t=="dark"?RGB(25,25,27):t=="light"?RGB(243,243,246):RGB(7,26,61);}
// one more line in start-log.txt, which keeps only its last few
void noteLine(const char*t){wstring f=dataDir()+L"\\start-log.txt";string old;if(FILE*h=_wfopen(f.c_str(),L"rb")){char b[4096];size_t n;while((n=fread(b,1,sizeof b,h))>0)old.append(b,n);fclose(h);}SYSTEMTIME s;GetLocalTime(&s);char d[40];snprintf(d,40,"%04d-%02d-%02d %02d:%02d:%02d ",s.wYear,s.wMonth,s.wDay,s.wHour,s.wMinute,s.wSecond);old+=d+string(t)+"\r\n";size_t p=old.size()>6000?old.find('\n',old.size()-5000):string::npos;if(p!=string::npos)old=old.substr(p+1);if(FILE*h=_wfopen(f.c_str(),L"wb")){fwrite(old.data(),1,old.size(),h);fclose(h);}}
