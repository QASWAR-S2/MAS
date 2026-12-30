# whenTx() of when.hpp against core.js, every minute from 13 hours before to 13 hours after, both languages
import subprocess,json
open('/tmp/w.cpp','w').write('#include "../when.hpp"\n#include <cstdio>\n#include <codecvt>\n#include <locale>\nint main(){std::wstring_convert<std::codecvt_utf8<wchar_t>> c;for(char k:{\'t\',\'e\',\'l\'})for(int en=0;en<2;en++)for(int m=-780;m<=780;m++)puts(c.to_bytes(whenTx(k,m,en)).c_str());}')
subprocess.check_call(['g++','-std=c++17','-w','/tmp/w.cpp','-o','/tmp/w']);a=subprocess.check_output('/tmp/w').decode().split('\n')[:-1]
b=subprocess.check_output(['node','-e',"global.self=global;require('../../phone/web/core.js');const o=[];for(const k of 'tel')for(let e=0;e<2;e++)for(let m=-780;m<=780;m++)o.push(MasCore.whenTx(k,m,!!e));console.log(o.join('\\n'))"]).decode().split('\n')[:-1]
print(len(a),len(b),'different',sum(x!=y for x,y in zip(a,b)));f=lambda k,e,m:b['tel'.index(k)*2*1561+e*1561+m+780]
for m in(1,2,3,5,10,11,15,30,60,65,120,0,-1,-2,-5,-20,-60):print(m,'|',f('t',0,m),'|',f('e',0,m),'|',f('t',1,m))
