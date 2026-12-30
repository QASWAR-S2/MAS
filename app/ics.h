// Reads an iCalendar file (RFC 5545, what Google hands out) and lays its events out on real days. No Windows in here, so it can be checked anywhere.
#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <functional>
#include <climits>
#include <cstdlib>
struct CalEv{std::string cal,t,l;long long s=0,e=0;bool all=false,lec=false;}; // s,e: minutes of local wall time since 1970; e is the moment it ends (all-day: midnight after the last day)
namespace ics{
typedef long long ll;typedef std::string str;
inline ll days(ll y,ll m,ll d){y-=m<=2;ll era=(y>=0?y:y-399)/400,yoe=y-era*400,doy=(153*(m+(m>2?-3:9))+2)/5+d-1,doe=yoe*365+yoe/4-yoe/100+doy;return era*146097+doe-719468;}
inline void civil(ll z,int&y,int&m,int&d){z+=719468;ll era=(z>=0?z:z-146096)/146097,doe=z-era*146097,yoe=(doe-doe/1460+doe/36524-doe/146096)/365,doy=doe-(365*yoe+yoe/4-yoe/100),mp=(5*doy+2)/153;d=(int)(doy-(153*mp+2)/5+1);m=(int)(mp<10?mp+3:mp-9);y=(int)(yoe+era*400+(m<=2));}
inline int wday(ll z){return(int)(((z+4)%7+7)%7);} // 0 Sunday
inline ll fdiv(ll a,ll b){ll q=a/b;return q*b>a?q-1:q;}
inline int mdays(int y,int m){static const int L[]={31,28,31,30,31,30,31,31,30,31,30,31};return L[m-1]+(m==2&&((y%4==0&&y%100)||y%400==0));}
inline str up(str s){for(auto&c:s)if(c>='a'&&c<='z')c-=32;return s;}
struct Prop{str n,v;std::map<str,str> p;};
inline Prop prop(const str&l){Prop r;size_t i=0,n=l.size();bool q=false;size_t st=0;str key;int mode=0;auto put=[&](size_t e){str x=l.substr(st,e-st);if(mode==0)r.n=up(x);else{size_t k=x.find('=');if(k!=str::npos){str v=x.substr(k+1);if(v.size()>1&&v[0]=='"'&&v.back()=='"')v=v.substr(1,v.size()-2);r.p[up(x.substr(0,k))]=v;}}};for(;i<n;i++){char c=l[i];if(c=='"')q=!q;else if(!q&&(c==';'||c==':')){put(i);st=i+1;mode=1;if(c==':'){r.v=l.substr(i+1);break;}}}return r;}
inline str text(const str&s){str r;for(size_t i=0;i<s.size();i++)if(s[i]=='\\'&&i+1<s.size()){char c=s[++i];r+=c=='n'||c=='N'?' ':c;}else if((unsigned char)s[i]>=32||s[i]=='\t')r+=s[i];return r;}
inline std::vector<str> split(const str&s,char c){std::vector<str> r;size_t a=0;for(;;){size_t b=s.find(c,a);r.push_back(s.substr(a,b==str::npos?b:b-a));if(b==str::npos)break;a=b+1;}return r;}
struct Tm{ll m=LLONG_MIN;bool date=false,utc=false;str tz;bool ok()const{return m!=LLONG_MIN;}}; // minutes of wall time in its own zone
inline bool digits(const str&s,size_t a,size_t n){if(a+n>s.size())return false;for(size_t i=a;i<a+n;i++)if(s[i]<'0'||s[i]>'9')return false;return true;}
inline Tm when(const str&v,const std::map<str,str>&p){Tm t;if(!digits(v,0,8))return t;int y=atoi(v.substr(0,4).c_str()),m=atoi(v.substr(4,2).c_str()),d=atoi(v.substr(6,2).c_str());if(y<1800||y>3000||m<1||m>12||d<1||d>31)return t;t.m=days(y,m,d)*1440;if(v.size()<15||v[8]!='T'||!digits(v,9,6)){t.date=true;return t;}t.m+=atoi(v.substr(9,2).c_str())*60+atoi(v.substr(11,2).c_str());t.utc=v.back()=='Z';auto i=p.find("TZID");if(i!=p.end()&&!t.utc)t.tz=i->second;return t;}
inline ll dur(const str&s){ll r=0,n=0;int g=1;bool t=false;for(char c:s){if(c=='-')g=-1;else if(c>='0'&&c<='9')n=n*10+c-'0';else{if(c=='T')t=true;else if(c=='W')r+=n*10080;else if(c=='D')r+=n*1440;else if(c=='H')r+=n*60;else if(c=='M'&&t)r+=n;n=0;}}return g*r;}
struct Rule{bool on=false;str f;int iv=1,count=0,wk=1;Tm until;std::vector<std::pair<int,int>> by;std::vector<int> md,mo,pos;}; // by: (nth, weekday)
inline int wd(const str&s){static const char*D[]={"SU","MO","TU","WE","TH","FR","SA"};for(int i=0;i<7;i++)if(s==D[i])return i;return -1;}
inline Rule rule(const str&v){Rule r;for(auto&x:split(up(v),';')){size_t k=x.find('=');if(k==str::npos)continue;str a=x.substr(0,k),b=x.substr(k+1);auto ints=[&](std::vector<int>&o){for(auto&q:split(b,','))if(int n=atoi(q.c_str()))o.push_back(n);};
 if(a=="FREQ"){r.f=b;r.on=b=="DAILY"||b=="WEEKLY"||b=="MONTHLY"||b=="YEARLY";}else if(a=="INTERVAL")r.iv=std::max(1,atoi(b.c_str()));else if(a=="COUNT")r.count=atoi(b.c_str());else if(a=="UNTIL")r.until=when(b,{});else if(a=="WKST"){int w=wd(b);if(w>=0)r.wk=w;}
 else if(a=="BYDAY"){for(auto&q:split(b,','))if(q.size()>=2){int w=wd(q.substr(q.size()-2));if(w>=0)r.by.push_back({atoi(q.c_str()),w});}}else if(a=="BYMONTHDAY")ints(r.md);else if(a=="BYMONTH")ints(r.mo);else if(a=="BYSETPOS")ints(r.pos);}return r;}
// the days a rule lands on, in order, starting from day d0; f says false to stop. from: days before it only matter for counting
template<class F>inline void walk(const Rule&r,ll d0,ll from,F f){int y0,m0,dd;civil(d0,y0,m0,dd);auto inMo=[&](int m){return r.mo.empty()||std::find(r.mo.begin(),r.mo.end(),m)!=r.mo.end();};ll k=0;
 if(!r.count&&from>d0){ll g=from-d0;k=r.f=="DAILY"?g/r.iv:r.f=="WEEKLY"?g/7/r.iv:r.f=="MONTHLY"?g/31/r.iv:g/366/r.iv;k=std::max(0LL,k-1);}
 auto month=[&](int y,int m,std::vector<ll>&o){int n=mdays(y,m);ll a=days(y,m,1);std::set<ll> s;if(r.md.size())for(int x:r.md){int q=x<0?n+x+1:x;if(q>=1&&q<=n){ll z=a+q-1;if(r.by.size()){bool ok=false;for(auto&b:r.by)ok|=b.second==wday(z);if(!ok)continue;}s.insert(z);}}else for(auto&b:r.by){int w=(b.second-wday(a)+7)%7;if(!b.first){for(int q=w;q<n;q+=7)s.insert(a+q);}else if(b.first>0){int q=w+7*(b.first-1);if(q<n)s.insert(a+q);}else{int q=w+7*((n-1-w)/7)+7*(b.first+1);if(q>=0)s.insert(a+q);}}for(ll z:s)o.push_back(z);};
 for(int guard=0;guard<60000;guard++,k++){std::vector<ll> o;
  if(r.f=="DAILY"){ll z=d0+k*r.iv;int y,m,d;civil(z,y,m,d);bool ok=inMo(m);if(ok&&r.by.size()){ok=false;for(auto&b:r.by)ok|=b.second==wday(z);}if(ok&&r.md.size()){ok=false;for(int x:r.md)ok|=x==d||x<0&&mdays(y,m)+x+1==d;}if(ok)o.push_back(z);}
  else if(r.f=="WEEKLY"){ll a=d0-(wday(d0)-r.wk+7)%7+k*7*r.iv;for(int i=0;i<7;i++){ll z=a+i;int y,m,d;civil(z,y,m,d);bool ok=r.by.empty()?wday(z)==wday(d0):false;for(auto&b:r.by)ok|=b.second==wday(z);if(ok&&inMo(m))o.push_back(z);}}
  else if(r.f=="MONTHLY"){ll q=(ll)y0*12+m0-1+k*r.iv;int y=(int)(q/12),m=(int)(q%12)+1;if(inMo(m)){if(r.by.empty()&&r.md.empty()){if(dd<=mdays(y,m))o.push_back(days(y,m,dd));}else month(y,m,o);}}
  else{int y=y0+(int)k*r.iv;if(r.mo.empty()&&r.by.size()&&r.md.empty()){ll a=days(y,1,1),n=days(y+1,1,1)-a;std::set<ll> s;for(auto&b:r.by){int w=(b.second-wday(a)+7)%7;if(!b.first)for(ll q=w;q<n;q+=7)s.insert(a+q);else{ll q=b.first>0?w+7*(b.first-1):w+7*((n-1-w)/7)+7*(b.first+1);if(q>=0&&q<n)s.insert(a+q);}}for(ll z:s)o.push_back(z);}
   else{std::vector<int> mo=r.mo.empty()?std::vector<int>{m0}:r.mo;std::sort(mo.begin(),mo.end());for(int m:mo)if(m>=1&&m<=12){if(r.by.empty()&&r.md.empty()){if(dd<=mdays(y,m))o.push_back(days(y,m,dd));}else month(y,m,o);}}}
  if(r.pos.size()&&o.size()){std::set<ll> s;for(int p:r.pos){ll i=p>0?p-1:(ll)o.size()+p;if(i>=0&&i<(ll)o.size())s.insert(o[i]);}o.assign(s.begin(),s.end());}
  for(ll z:o)if(z>=d0&&!f(z))return;if(!r.count&&d0+k*r.iv>4000000)return;}}
struct Obs{ll s;int off;Rule r;std::vector<ll> rd;};struct Zone{std::vector<Obs> o;};
inline int offs(const str&v){if(v.size()<5)return 0;int h=atoi(v.substr(1,2).c_str()),m=atoi(v.substr(3,2).c_str());return(v[0]=='-'?-1:1)*(h*60+m);}
// how far a zone is from UTC at one of its own wall times
inline int zoneOff(const Zone&z,ll t){ll best=LLONG_MIN;int off=0;ll first=LLONG_MAX;for(auto&o:z.o){ll at=LLONG_MIN;if(o.s<=t)at=o.s;for(ll x:o.rd)if(x<=t)at=std::max(at,x);if(o.r.on&&o.s<=t){ll d0=fdiv(o.s,1440),tm=o.s-d0*1440;int n=0;walk(o.r,d0,fdiv(t,1440)-800,[&](ll d){ll x=d*1440+tm;if(o.r.count&&++n>o.r.count)return false;if(x>t||(o.r.until.ok()&&x>o.r.until.m+1440))return false;at=std::max(at,x);return true;});}if(at>best){best=at;off=o.off;}if(best==LLONG_MIN&&o.s<first){first=o.s;off=o.off;}}return off;}
struct Item{str uid,t,l;Tm s,e,rid;ll len=-1;Rule r;std::vector<Tm> ex,rd;bool off=false;};
// local(utcMinutes) gives the PC's own offset in minutes. Everything that touches [t0,t1) (local minutes) comes back, sorted
inline bool parse(const str&src,ll t0,ll t1,const std::function<int(ll)>&local,std::vector<CalEv>&out,str*name=0){
 if(src.find("BEGIN:VCALENDAR")==str::npos)return false;std::vector<Item> it;std::map<str,Zone> zs;str deft,zid;Item c;Obs ob;Zone zn;int in=0,skip=0;std::vector<std::pair<str,Prop>> dummy;
 auto line=[&](const str&l){Prop p=prop(l);if(p.n=="BEGIN"){str v=up(p.v);if(skip||(in&&v!="STANDARD"&&v!="DAYLIGHT")){skip++;return;}if(v=="VEVENT"){in=1;c=Item();}else if(v=="VTIMEZONE"){in=2;zn=Zone();zid.clear();}else if(v=="STANDARD"||v=="DAYLIGHT"){in=3;ob=Obs{LLONG_MIN,0,{},{}};}else if(v!="VCALENDAR")skip++;return;}
  if(p.n=="END"){if(skip){skip--;return;}str v=up(p.v);if(v=="VEVENT"){if(c.s.ok()&&it.size()<60000)it.push_back(c);in=0;}else if(v=="VTIMEZONE"){zs[zid]=zn;in=0;}else if(v=="STANDARD"||v=="DAYLIGHT"){if(ob.s!=LLONG_MIN)zn.o.push_back(ob);in=2;}return;}
  if(skip)return;if(!in){if(p.n=="X-WR-CALNAME"&&name)*name=text(p.v);else if(p.n=="X-WR-TIMEZONE")deft=p.v;return;}
  if(in==2){if(p.n=="TZID")zid=p.v;return;}if(in==3){if(p.n=="DTSTART")ob.s=when(p.v,{}).m;else if(p.n=="TZOFFSETTO")ob.off=offs(p.v);else if(p.n=="RRULE")ob.r=rule(p.v);else if(p.n=="RDATE")for(auto&x:split(p.v,','))ob.rd.push_back(when(x,{}).m);return;}
  if(p.n=="UID")c.uid=p.v;else if(p.n=="SUMMARY")c.t=text(p.v);else if(p.n=="LOCATION")c.l=text(p.v);else if(p.n=="DTSTART")c.s=when(p.v,p.p);else if(p.n=="DTEND")c.e=when(p.v,p.p);else if(p.n=="DURATION")c.len=dur(p.v);else if(p.n=="RRULE")c.r=rule(p.v);else if(p.n=="RECURRENCE-ID")c.rid=when(p.v,p.p);else if(p.n=="STATUS")c.off=up(p.v)=="CANCELLED";
  else if(p.n=="EXDATE"||p.n=="RDATE")for(auto&x:split(p.v,',')){Tm t=when(x,p.p);if(t.ok())(p.n[0]=='E'?c.ex:c.rd).push_back(t);}};
 {str cur;size_t i=0,n=src.size();while(i<=n){size_t j=src.find('\n',i);if(j==str::npos)j=n;size_t e=j;while(e>i&&src[e-1]=='\r')e--;if(e>i&&(src[i]==' '||src[i]=='\t'))cur.append(src,i+1,e-i-1);else{if(cur.size())line(cur);cur.assign(src,i,e-i);}i=j+1;}if(cur.size())line(cur);}
 std::map<str,std::map<ll,int>> cache;auto toUtc=[&](const Tm&t)->ll{if(t.utc)return t.m;str z=t.tz.empty()?deft:t.tz;auto i=zs.find(z);if(i!=zs.end()){auto&q=cache[z];ll d=fdiv(t.m,60);auto k=q.find(d);if(k==q.end())k=q.emplace(d,zoneOff(i->second,t.m)).first;return t.m-k->second;}return up(z)=="UTC"||up(z)=="ETC/UTC"||up(z)=="GMT"?t.m:t.m-local(t.m-local(t.m));};
 auto loc=[&](ll u){return u+local(u);};
 std::map<str,std::set<ll>> moved;for(auto&x:it)if(x.rid.ok())moved[x.uid].insert(x.rid.date?x.rid.m:toUtc(x.rid));
 for(auto&x:it){if(x.off)continue;bool all=x.s.date;ll len=x.e.ok()?(all?x.e.m-x.s.m:toUtc(x.e)-toUtc(x.s)):x.len>=0?x.len:all?1440:0;if(len<0)len=0;if(all&&len<1440)len=1440;std::set<ll> ex;for(auto&t:x.ex)ex.insert(all||t.date?fdiv(t.m,1440)*1440:toUtc(t));bool exDay=false;for(auto&t:x.ex)exDay|=t.date&&!all;const std::set<ll>*mv=0;if(!x.rid.ok()){auto i=moved.find(x.uid);if(i!=moved.end())mv=&i->second;}std::set<ll> seen;
  auto add=[&](ll wall){Tm t=x.s;t.m=wall;ll key=all?wall:toUtc(t);if(ex.count(key)||(exDay&&ex.count(fdiv(wall,1440)*1440))||(mv&&(mv->count(key)||mv->count(fdiv(wall,1440)*1440))))return;if(!seen.insert(key).second)return;CalEv v;v.all=all;v.s=all?wall:loc(key);v.e=all?wall+len:loc(key+len);if(v.e<v.s)v.e=v.s;if((v.e>t0||v.s>=t0)&&v.s<t1&&out.size()<20000){v.t=x.t;v.l=x.l;out.push_back(v);}};
  if(!x.r.on||x.rid.ok()){add(x.s.m);}else{ll d0=fdiv(x.s.m,1440),tm=x.s.m-d0*1440;int n=0;bool first=false;ll from=fdiv(t0-len,1440)-2;walk(x.r,d0,from,[&](ll d){ll w=d*1440+tm;if(d==d0)first=true;n++;if(x.r.count&&n>x.r.count)return false;if(x.r.until.ok()){const Tm&u=x.r.until;Tm q=x.s;q.m=w;if(u.date?d>fdiv(u.m,1440):all?w>u.m:u.utc?toUtc(q)>u.m:w>u.m)return false;}if(w>=t1+2880)return false;if(d>=from)add(w);return true;});if(!first&&!x.r.count&&d0>=from)add(x.s.m);}
  for(auto&t:x.rd){Tm q=t;add(q.utc&&!x.s.utc&&!all?loc(q.m):q.m);}}
 std::sort(out.begin(),out.end(),[](const CalEv&a,const CalEv&b){return a.s!=b.s?a.s<b.s:a.all!=b.all?a.all:a.t<b.t;});return true;}
}
