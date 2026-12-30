// g++ -std=c++20 -I.. zone.cpp && ./a.out : screens beside and above each other, every scale, the notch moved sideways
#include "../zone.hpp"
#include <cstdio>
#include <algorithm>
int main(){long M[][4]={{0,0,1920,1080},{-2560,-200,0,1240},{1920,0,5760,2160},{0,-1080,1920,0},{-1080,0,0,1920}};int bad=0,n=0;for(auto&m:M)for(double sc:{1.,1.25,1.5,1.75,2.,2.6})for(double px:{.04,.3,.5,.96})for(int thin=0;thin<2;thin++){
 long W=(long)std::ceil(480*sc),L=std::clamp((long)(m[0]+(m[2]-m[0])*px)-W/2,m[0]-W/4,m[2]-W*3/4),c=L+W/2;double w=thin?96:110,y=thin?3:8,h=thin?6:36;ZoneBox z=zoneBox(thin,w,y,h);
 auto in=[&](long X,long Y){ZoneP q=zoneAt(X,Y,L,L+W,m[0],m[1],m[2],m[3],sc);return q.here&&zoneIn(z,q.x,q.y);};auto ck=[&](bool v,bool e,const char*t){n++;if(v!=e){bad++;printf("bad %s screen %ld %ld scale %g at %g thin %d\n",t,m[0],m[1],sc,px,thin);}};
 ck(in(c,m[1]),1,"edge");ck(in(c,m[1]-1),0,"screen above");long e=(long)((z.half-1)*sc),o=(long)((z.half+2)*sc);if(c-e>=m[0])ck(in(c-e,m[1]+2),1,"left");if(c+e<m[2])ck(in(c+e,m[1]+2),1,"right");ck(in(c+o,m[1]+2),0,"past right");ck(in(c-o,m[1]+2),0,"past left");ck(in(c,m[1]+(long)((z.bottom+1)*sc)),0,"below");for(long X=c-o-600;X<c+o+600;X+=7)if((X<m[0]||X>=m[2])&&in(X,m[1]+2))ck(1,0,"other screen beside");}
 // resting: 0.15 s in one spot opens; moving on, however slowly past 14 units, starts again; leaving forgets
 for(double v:{0.,60.,150.,400.,1500.}){Rest r;bool f=false;for(int t=0;t<(v?int(200/v*1000):400);t+=30)f|=r.feed(true,-100+v*t/1000,2,1000+t,150);n++;if(f!=(v<=60)){bad++;printf("bad rest at %g units/s\n",v);}}{Rest r;r.feed(true,0,0,1,150);r.feed(false,0,0,100,150);n++;if(r.feed(true,0,0,170,150))bad++;}
 printf("%d checks, %d bad\n",n,bad);return bad;}
