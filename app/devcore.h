// One person's devices, the merging half. The C++ twin of web/core.js: the same names, the same order, the same results (vec.cpp proves it with vectors.json).
// Needs nlohmann json. No Windows, no network, no clock in here.
#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <cmath>
#include <algorithm>
namespace dev{
using nlohmann::json;using std::string;
struct Ctx{double now=0;string dev;bool base=false;};
struct Ty{const char*list;std::set<string> in;json fresh;};
inline const std::map<char,Ty>&T(){static const std::map<char,Ty> m={{'t',{"tasks",{"att","out"},{{"status","todo"}}}},{'p',{"projects",{"milestones","att","out"},{{"status","active"},{"milestones",json::array()}}}},{'o',{"goals",{},json::object()}},{'h',{"habits",{},{{"log",json::object()}}}},{'g',{"pages",{"blocks"},{{"blocks",json::array()}}}},{'e',{"events",{},json::object()}},{'l',{"terms",{"subs","hol"},{{"subs",json::array()},{"hol",json::array()}}}},{'x',{"trash",{},json::object()}}};return m;}
inline const std::set<string>&own(char t){static const std::set<string> a={"project","today","habit","spent","wk","mv","fk"},b={"goal","log","spent"},c={"fav","open"},z;return t=='t'?a:t=='p'?b:t=='g'?c:z;}
inline const char*const SET[]={"city","noCity","padj","weekStart","h24","focusMin","rounds","fmode","xpOn","sections","quotes","cals","calMin","dhikr.list"};inline const char*const START[]={"lang","theme","accent","ui"};
inline string sv(const json&o,const char*k){auto i=o.find(k);return i!=o.end()&&i->is_string()?i->get<string>():"";}
inline bool lst(char t,const string&k){auto i=T().find(t);return i!=T().end()&&i->second.in.count(k);}
inline json flat(char t,const json&o,bool mine){json F=json::object();bool num=t=='h'&&(sv(o,"type")=="num"||sv(o,"type")=="time");for(auto&e:o.items()){const string&k=e.key();const json&v=e.value();if(k=="id"||k[0]=='_'||k=="sh"||v.is_null()||(mine&&!own(t).count(k)))continue;
  if(lst(t,k)&&v.is_array()&&std::all_of(v.begin(),v.end(),[](const json&x){return x.is_object()&&sv(x,"id").size();})){json ids=json::array();std::set<string> seen;for(auto&x:v){string d=sv(x,"id");if(!seen.insert(d).second)continue;F[k+"/"+d]=x;ids.push_back(d);}F[k+"#"]=ids;}
  else if(t=='h'&&k=="log"&&v.is_object()){for(auto&d:v.items())if(!d.value().is_null()&&d.value()!=json(0))F[(num?"@log:":"log:")+d.key()]=d.value();}
  else if(t=='t'&&k=="spent"&&v.is_number()){if(v!=json(0))F["@spent"]=v;}else F[k]=v;}return F;}
inline string num(const json&v){return v.is_number()?json(std::floor(v.get<double>())==v.get<double>()?json((long long)v.get<double>()):v).dump():"0";}
inline string focKey(const json&l){return "s|"+sv(l,"date")+"|"+sv(l,"at")+"|"+num(l.contains("min")?l["min"]:json())+"|"+sv(l,"task")+"|"+sv(l,"habit");}
inline double tm(const json&a){return a[1].get<double>();}
inline bool newer(const json&a,const json*b){return !b||tm(a)>tm(*b)||(tm(a)==tm(*b)&&a[2].get_ref<const string&>()>(*b)[2].get_ref<const string&>());}
inline const json*fld(const json&r,const string&k){auto&f=r["f"];auto i=f.find(k);return i==f.end()?nullptr:&*i;}
inline bool dead(const json&r){auto*x=fld(r,"_del");if(!x)return false;for(auto&e:r["f"].items())if(e.key()!="_del"&&newer(e.value(),x))return false;return true;}
inline json rec(){return{{"v",0},{"f",json::object()},{"n",json::object()},{"d",0},{"m",0}};}
inline void touch(json&r,const string&k,const json&v,const Ctx&c){auto*o=fld(r,k),*x=fld(r,"_del");if(!r["n"].contains(k))r["n"][k]=o?(*o)[1]:json(0);double t=c.base?1:std::max({c.now,o?tm(*o)+1:0.0,x?tm(*x)+1:0.0});r["f"][k]=json::array({v,(long long)t,c.dev});r["d"]=1;}
// "spent@dev" and "log:DATE@dev" are the devices' shares of one amount
inline size_t share(const string&k){size_t p=k.find('@');return p!=string::npos&&(k.compare(0,p,"spent")==0||k.compare(0,4,"log:")==0)?p:0;}
inline json sum(const json&a,const json&b){if(a.is_number_float()||b.is_number_float())return a.get<double>()+b.get<double>();return a.get<long long>()+b.get<long long>();}
inline json vals(const json&r,bool any=false){json V=json::object(),s=json::object();if(!any&&dead(r))return V;for(auto&e:r["f"].items()){const string&k=e.key();const json&v=e.value()[0];if(k[0]=='_'||v.is_null())continue;size_t p=share(k);if(p){string b=k.substr(0,p);s[b]=s.contains(b)?sum(s[b],v):v;}else V[k]=v;}for(auto&e:s.items())if(!V.contains(e.key())&&e.value()!=json(0))V[e.key()]=e.value();return V;}
inline json only(char t,bool mine,json V){if(!mine)return V;for(auto i=V.begin();i!=V.end();)if(!own(t).count(i.key().substr(0,i.key().find_first_of("/#:"))))i=V.erase(i);else ++i;return V;}
inline void trim(json&r){if(!fld(r,"_del")||r["f"].dump(-1,' ',false,json::error_handler_t::replace).size()<=8000||!dead(r))return;json d=*fld(r,"_del");r["f"]={{"_del",d}};for(auto i=r["n"].begin();i!=r["n"].end();)if(i.key()!="_del")i=r["n"].erase(i);else ++i;}
inline void amount(json&r,const string&b,const json&to,const Ctx&c){json o=0;string me=b+"@"+c.dev;for(auto&e:r["f"].items())if(e.key().rfind(b+"@",0)==0&&e.key()!=me&&e.value()[0].is_number())o=sum(o,e.value()[0]);auto*p=fld(r,b);if(p&&!(*p)[0].is_null())touch(r,b,json(),c);json neg=o.is_number_float()?json(-o.get<double>()):json(-o.get<long long>());touch(r,me,sum(to,neg),c);}
inline void scan(json&r,const json&F,const Ctx&c,char t,bool mine){bool was=dead(r);const json V=only(t,mine,vals(r));
 for(auto&e:F.items()){bool am=e.key()[0]=='@';string k=am?e.key().substr(1):e.key();if(!was&&V.contains(k)&&V[k]==e.value())continue;if(am)amount(r,k,e.value(),c);else touch(r,k,e.value(),c);}
 const json W=was?only(t,mine,vals(r,true)):V;if(!was||!F.empty())for(auto&e:W.items())if(!F.contains(e.key())&&!F.contains("@"+e.key())){auto*p=fld(r,e.key());if(p&&!(*p)[0].is_null())touch(r,e.key(),json(),c);else amount(r,e.key(),0,c);}
 if(was&&F.empty())touch(r,"_new",1,c);}
inline void kill(json&r,const Ctx&c){double t=0;for(auto&e:r["f"].items())t=std::max(t,tm(e.value()));auto*o=fld(r,"_del");if(!r["n"].contains("_del"))r["n"]["_del"]=o?(*o)[1]:json(0);r["f"]["_del"]=json::array({1,(long long)std::max(c.now,t+1),c.dev});r["d"]=1;trim(r);}
inline bool merge(json&r,const json&f){bool ahead=false;for(auto&e:f.items()){const json&x=e.value();if(!x.is_array()||x.size()!=3||!x[1].is_number()||!x[2].is_string())continue;auto*o=fld(r,e.key());if(newer(x,o)){r["f"][e.key()]=x;r["n"].erase(e.key());}else if(newer(*o,&x))ahead=true;}
 trim(r);for(auto i=r["n"].begin();i!=r["n"].end();)if(!r["f"].contains(i.key()))i=r["n"].erase(i);else ++i;if(!ahead)for(auto&e:r["f"].items())if(!f.contains(e.key())){ahead=true;break;}r["d"]=ahead?1:0;return ahead;}
inline void shift(json&r,double by){for(auto&e:r["n"].items())if(r["f"].contains(e.key())&&tm(r["f"][e.key()])!=1)r["f"][e.key()][1]=(long long)std::max(tm(r["f"][e.key()])+by,e.value().get<double>()+1);}
inline void setField(char t,json&o,const string&k,const json&v){size_t p;auto arr=[&](const string&a)->json&{if(!o.contains(a)||!o[a].is_array())o[a]=json::array();return o[a];};
 if(t=='h'&&k.rfind("log:",0)==0){if(!o.contains("log")||!o["log"].is_object())o["log"]=json::object();if(v.is_null())o["log"].erase(k.substr(4));else o["log"][k.substr(4)]=v;return;}
 if((p=k.find('/'))!=string::npos&&p>0&&lst(t,k.substr(0,p))){json&l=arr(k.substr(0,p));string d=k.substr(p+1);for(size_t i=0;i<l.size();i++)if(sv(l[i],"id")==d){if(v.is_null())l.erase(i);else l[i]=v;return;}if(!v.is_null())l.push_back(v);return;}
 if(k.size()&&k.back()=='#'){string a=k.substr(0,k.size()-1);if(v.is_null()){auto i=T().find(t);if(o.contains(a)&&o[a].is_array()&&o[a].empty()&&!(i!=T().end()&&i->second.fresh.contains(a)))o.erase(a);return;}json r=arr(a),n=json::array();for(auto&d:v)for(size_t j=0;j<r.size();j++)if(r[j].contains("id")&&r[j]["id"]==d){n.push_back(r[j]);r.erase(j);break;}for(auto&x:r)n.push_back(x);o[a]=n;return;}
 if(v.is_null())o.erase(k);else o[k]=v;}
// [field, value here or null, value wanted or null]; list order comes last
struct Ch{string k;json was,to;};
inline std::vector<Ch> diff(const json&A,const json&B){std::vector<Ch> l;for(auto&e:A.items())if(!B.contains(e.key()))l.push_back({e.key(),e.value(),json()});for(auto&e:B.items())if(!A.contains(e.key())||A[e.key()]!=e.value())l.push_back({e.key(),A.contains(e.key())?A[e.key()]:json(),e.value()});std::stable_sort(l.begin(),l.end(),[](const Ch&a,const Ch&b){return(a.k.back()=='#')<(b.k.back()=='#');});return l;}
}
