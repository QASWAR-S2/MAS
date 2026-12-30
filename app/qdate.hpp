// Reading a day and a time out of what is typed. The same thing as qd.js, line by line; change both or neither (test/phrases.txt runs through the two and compares).
// Plain C++ without Windows, so it can be tested anywhere. HJ: the first day of every Hijri month (hijri.h, Umm al-Qura)
#pragma once
#include <string>
#include <vector>
#include <algorithm>
namespace qd{using std::wstring;using std::vector;typedef long long ll;
struct Res{bool has=false;ll day=0;int hy=0,hm=0,hd=0;vector<bool> drop;std::string time;int pr=0;};
inline bool in(const wchar_t*l,const wstring&s){if(s.empty())return false;wstring p=L" "+s+L" ",q=wstring(L" ")+l+L" ";return q.find(p)!=wstring::npos;}
static const wchar_t*const WD[7]={L"الاحد sunday",L"الاثنين الاتنين monday",L"الثلاثاء الثلاثا الثلوث tuesday",L"الاربعاء الاربعا الربوع wednesday",L"الخميس thursday",L"الجمعه friday",L"السبت saturday"};
static const wchar_t*const TOM=L"بكره بكرا باكر غدا tomorrow",*const TOD=L"اليوم الليله today tonight",*const NX=L"الجاي الجايه القادم القادمه المقبل",*const UN=L"دقيقه دقايق دقائق ساعه ساعات ثانيه مره مرات صفحه صفحات",*const AMW=L"ص صباحا الصبح الصباح الفجر فجرا am",*const PMW=L"م مساء العصر عصرا المغرب العشاء العشا الليل ليلا الليله الظهر ظهرا pm tonight",*const PR=L"يوم في بتاريخ تاريخ on";
static const wchar_t*const GM[12]={L"يناير january jan",L"فبراير february feb",L"مارس march mar",L"ابريل april apr",L"مايو may",L"يونيو يونيه june jun",L"يوليو يوليه july jul",L"اغسطس august aug",L"سبتمبر september sep sept",L"اكتوبر october oct",L"نوفمبر november nov",L"ديسمبر december dec"};
static const wchar_t*const HM[12]={L"محرم المحرم muharram",L"صفر safar",L"",L"",L"",L"",L"رجب rajab",L"شعبان shaaban shaban",L"رمضان ramadan",L"شوال shawwal",L"ذوالقعده ذيالقعده القعده",L"ذوالحجه ذيالحجه الحجه"};
inline ll dn(int y,int m,int d){y-=m<=2;ll era=(y>=0?y:y-399)/400;int yoe=(int)(y-era*400),doy=(153*(m+(m>2?-3:9))+2)/5+d-1,doe=yoe*365+yoe/4-yoe/100+doy;return era*146097+doe-719468;}
inline void cv(ll z,int&y,int&m,int&d){z+=719468;ll era=(z>=0?z:z-146096)/146097,doe=z-era*146097,yoe=(doe-doe/1460+doe/36524-doe/146096)/365,doy=doe-(365*yoe+yoe/4-yoe/100),mp=(5*doy+2)/153;d=(int)(doy-(153*mp+2)/5+1);m=(int)(mp<10?mp+3:mp-9);y=(int)(yoe+era*400+(m<=2));}
inline int ml(int y,int m){static const int L[]={31,28,31,30,31,30,31,31,30,31,30,31};return m==2&&(y%4==0&&y%100!=0||y%400==0)?29:L[m-1];}
inline bool okd(int y,int m,int d){return m>=1&&m<=12&&d>=1&&d<=ml(y,m);}
inline bool hs(int y,int m,ll&s,int&l){int i=(y-HJ_Y)*12+m-HJ_M;if(i<0||i+1>=HJ_N)return false;s=HJ[i];l=HJ[i+1]-HJ[i];return true;}
inline bool hof(ll n,int&y,int&m,int&d){for(int i=0;i+1<HJ_N;i++)if(HJ[i]<=n&&HJ[i+1]>n){int k=i+HJ_M-1;y=HJ_Y+k/12;m=k%12+1;d=(int)(n-HJ[i]+1);return true;}return false;}
inline int num(const wstring&z,int a,int b){size_t i=0;int v=0;while(i<z.size()&&z[i]>=L'0'&&z[i]<=L'9'&&i<3)v=v*10+(z[i++]-L'0');if(!i)return 0;wstring r=z.substr(i);if(!r.empty()&&r!=L"st"&&r!=L"nd"&&r!=L"rd"&&r!=L"th")return 0;return v>=a&&v<=b?v:0;}
// digits separated by one kind of mark: "15/1/2027" -> 15,1,2027 with their lengths
inline bool cut(const wstring&s,wchar_t c,vector<int>&v,vector<int>&n){v.clear();n.clear();int x=0,k=0;for(size_t i=0;i<=s.size();i++){if(i==s.size()||s[i]==c){if(!k||k>4)return false;v.push_back(x);n.push_back(k);x=k=0;}else if(s[i]>=L'0'&&s[i]<=L'9'){x=x*10+(s[i]-L'0');k++;}else return false;}return true;}
// a year of four digits between a and b, with the letter it is often written with
inline int year(wstring z,int a,int b,wchar_t t){if(z.size()==5&&z[4]==t&&t)z.pop_back();if(z.size()!=4)return 0;int v=0;for(wchar_t c:z){if(c<L'0'||c>L'9')return 0;v=v*10+(c-L'0');}return v>=a&&v<=b?v:0;}
inline bool G(ll today,int y,int m,int d,ll&o){if(y){if(!okd(y,m,d))return false;o=dn(y,m,d);return true;}int c,a,b;cv(today,c,a,b);for(int k=c;k<c+9;k++)if(okd(k,m,d)&&dn(k,m,d)>=today){o=dn(k,m,d);return true;}return false;}
inline bool H(ll today,int y,int m,int d,ll&o){if(d<1||d>30||m<1||m>12)return false;ll s;int l;if(y){if(!hs(y,m,s,l)||d>l)return false;o=s+d-1;return true;}int hy,a,b;if(!hof(today,hy,a,b))return false;for(int k=hy;k<hy+3;k++){if(!hs(k,m,s,l))return false;if(s+std::min(d,l)-1>=today){if(d>l)return false;o=s+d-1;return true;}}return false;}
inline Res read(const vector<wstring>&z,ll today,bool ev){Res r;int n=(int)z.size();r.drop.assign(n,false);auto&drop=r.drop;auto Z=[&](int i)->wstring{return i>=0&&i<n?z[i]:wstring();};int wd=(int)(((today+4)%7+7)%7);bool night=false;
 auto isWd=[&](const wstring&s){for(int k=0;k<7;k++)if(in(WD[k],s))return k;return -1;};auto gm=[&](const wstring&s){for(int k=0;k<12;k++)if(in(GM[k],s))return k+1;return 0;};
 auto hm=[&](int i,int&l){wstring a=Z(i),b=Z(i+1);l=0;if(a.empty())return 0;for(int k=0;k<12;k++)if(in(HM[k],a)){l=1;return k+1;}l=2;if(a==L"ربيع")return b==L"الاول"?3:b==L"الثاني"||b==L"الاخر"?4:0;if(a==L"جمادي"||a==L"جماد"||a==L"جمادا")return b==L"الاولي"||b==L"الاول"?5:in(L"الثانيه الاخره الثاني الاخر",b)?6:0;if(a==L"ذو"||a==L"ذي"||a==L"ذا")return b==L"القعده"?11:b==L"الحجه"?12:0;return 0;};
 auto take=[&](int a,int b){for(int i=a;i<b&&i<n;i++)drop[i]=true;for(int i=a-1;i>=0&&(in(PR,z[i])||isWd(z[i])>=0);i--)drop[i]=true;};auto set=[&](ll d){r.has=true;r.day=d;};ll o;
 // a written date
 for(int i=0;i<n&&!r.has;i++){const wstring&s=z[i];wstring p=Z(i-1);if(p==L"الساعه"||p==L"at")continue;vector<int> v,c;bool sl=cut(s,L'/',v,c)&&v.size()>1,da=!sl&&cut(s,L'-',v,c)&&v.size()==3;
  if((sl||da)&&v.size()==3&&c[0]==4&&c[1]<=2&&c[2]<=2){if(v[0]>=2000&&v[0]<=2100&&G(today,v[0],v[1],v[2],o)){set(o);take(i,i+1);}continue;}
  if((sl&&v.size()<=3||da)&&c[0]<=2&&c[1]<=2&&(v.size()==2||c[2]==4||(sl&&c[2]==2))){int y=v.size()==2?0:c[2]==2?2000+v[2]:v[2];if(!y&&!ev&&p!=L"يوم"&&p!=L"تاريخ"&&p!=L"بتاريخ")continue;bool hj=false;if(y>=1400&&y<=1500){if(H(today,y,v[1],v[0],o)){set(o);hj=true;r.hy=y;r.hm=v[1];r.hd=v[0];}}else if((!y||(y>=2000&&y<=2100))&&G(today,y,v[1],v[0],o))set(o);if(r.has)take(i,i+1+(hj&&Z(i+1)==L"ه"?1:0));continue;}
  int d=num(s,1,31);
  if(d){int g=gm(Z(i+1));if(g){int y=year(Z(i+2),2000,2100,L'م');if(G(today,y,g,d,o)){set(o);take(i,i+2+(y?1:0));}continue;}
   int l,k=hm(i+1,l);if(k){int e=i+1+l,y=year(Z(e),1400,1500,L'ه');if(H(today,y,k,d,o)){set(o);hof(o,r.hy,r.hm,r.hd);if(y)e++;if(Z(e)==L"ه")e++;take(i,e);}continue;}}
  int g=gm(s),e=g&&s[0]>=L'a'&&s[0]<=L'z'&&(s!=L"may"||p==L"on")?num(Z(i+1),1,31):0;if(e&&!gm(Z(i+2))){int y=year(Z(i+2),2000,2100,0);if(G(today,y,g,e,o)){set(o);take(i,i+2+(y?1:0));}continue;}
  if((s==L"يوم"||s==L"بتاريخ")&&p!=L"كل"){int d1=num(Z(i+1),1,31),l;if(!d1||gm(Z(i+2))||hm(i+2,l)||in(UN,Z(i+2)))continue;int y,mo,q;cv(today,y,mo,q);for(int k=0;k<14&&!r.has;k++){if(okd(y,mo,d1)&&dn(y,mo,d1)>=today)set(dn(y,mo,d1));if(++mo>12){mo=1;y++;}}if(r.has)take(i,i+2);}}
 // a word for a day
 for(int i=0;i<n&&!r.has;i++){const wstring&s=z[i];wstring p=Z(i-1),b=Z(i+1);int f=-1,e=i+1,a=i;
  if(s==L"بعد"){if(in(TOM,b)||b==L"غد"||b==L"يومين")f=2;else if(b==L"اسبوع")f=7;else if(b==L"اسبوعين")f=14;if(f>=0)e=i+2;else{int k=num(b,1,999);wstring u=Z(i+2);if(k&&(u==L"يوم"||u==L"ايام"))f=k;else if(k&&(u==L"اسبوع"||u==L"اسابيع"))f=k*7;if(f>=0)e=i+3;}}
  else if(s==L"in"){int k=num(b,1,999);if(!k&&b==L"a")k=1;wstring u=Z(i+2);if(k&&(u==L"day"||u==L"days"))f=k;else if(k&&(u==L"week"||u==L"weeks"))f=k*7;if(f>=0)e=i+3;}
  else if(in(TOM,s)&&!(s==L"باكر"&&(p==L"صباح"||p==L"الصباح")))f=1;else if(s==L"غد"&&p==L"يوم"){f=1;a=i-1;}
  else if(in(TOD,s)){f=0;night=s==L"الليله"||s==L"tonight";}
  else{int k=isWd(s);if(k>=0){f=(k-wd+7)%7;if(!f)f=7;if(in(NX,b))e=i+2;if(p==L"next")drop[i-1]=true;else for(int j=i-1;j>=0&&in(L"يوم on في",z[j]);j--)drop[j]=true;}}
  if(f>=0){set(today+f);for(int j=a;j<e&&j<n;j++)drop[j]=true;}}
 // the time
 for(int i=0;i<n&&r.time.empty();i++){if(drop[i])continue;const wstring&s=z[i];size_t q=0;int h=0,m=0;bool col=false;while(q<s.size()&&q<2&&s[q]>=L'0'&&s[q]<=L'9')h=h*10+(s[q++]-L'0');if(!q||h>23)continue;if(q<s.size()&&s[q]==L':'){if(q+2>=s.size()||s[q+1]<L'0'||s[q+1]>L'9'||s[q+2]<L'0'||s[q+2]>L'9')continue;m=(s[q+1]-L'0')*10+(s[q+2]-L'0');if(m>59)continue;col=true;q+=3;}wstring suf=s.substr(q);
  bool kw=Z(i-1)==L"الساعه"||Z(i-1)==L"at";wstring ap=suf.empty()?Z(i+1):suf;bool am=in(AMW,ap),pm=in(PMW,ap);if(!suf.empty()&&!am&&!pm)continue;if(!(kw||col||am||pm||(r.has&&i==n-1&&h>0&&h<=12)))continue;
  drop[i]=true;if(kw)drop[i-1]=true;if(suf.empty()&&(am||pm))drop[i+1]=true;if(pm){if(h<12&&!((ap==L"الظهر"||ap==L"ظهرا")&&h>9))h+=12;}else if(am){if(h==12)h=0;}else if(h>0&&(h<7||(night&&h<12)))h+=12;char t[16];snprintf(t,16,"%02d:%02d",h,m);r.time=t;}
 for(int i=0;i<n;i++){if(z[i]==L"!عاجل"||z[i]==L"عاجل"||z[i]==L"urgent"){r.pr=2;drop[i]=true;}else if(z[i]==L"!مهم"||z[i]==L"مهم!"){r.pr=1;drop[i]=true;}}return r;}
}
