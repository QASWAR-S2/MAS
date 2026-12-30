// Where the pointer counts as being on the notch although it is beside the shape. All in units before scaling, x from the middle of the shape, y from the top edge of its screen.
// Nothing here is a window: the zone only looks at where the pointer is, so presses, the wheel and drags go to whatever is underneath.
#pragma once
#include <cmath>
struct ZoneBox{double half,bottom;};
inline ZoneBox zoneBox(bool thin,double w,double y,double h){return thin?ZoneBox{w/2+44,std::fmax(14,y+h+6)}:ZoneBox{w/2+26,y+h+6};} // the line is 5 high, so it gets the most; the small floating notch: from the edge down to it
inline bool zoneIn(const ZoneBox&b,double x,double y){return std::fabs(x)<=b.half&&y>=0&&y<b.bottom;}
inline bool zoneNear(const ZoneBox&b,double x,double y){return std::fabs(x)<=b.half+220&&y>=0&&y<b.bottom+200;}
// a rest: the pointer stays within a small spot for this long. Passing through never adds up, however wide the zone is
struct Rest{double x=0,y=0;unsigned long long t=0;bool on=false;bool feed(bool in,double a,double b,unsigned long long now,unsigned ms){if(!in){on=false;return false;}if(!on||std::hypot(a-x,b-y)>14){x=a;y=b;t=now;on=true;return false;}return now-t>=ms;}};
// from the desktop's pixels to that measure. wl, wr: the sides of the notch's window; the screen it is on: l t r b (another screen may lie left of it or above it, with numbers below zero)
struct ZoneP{double x,y;bool here;};
inline ZoneP zoneAt(long px,long py,long wl,long wr,long l,long t,long r,long b,double sc){return{(px-(wl+wr)/2.)/sc,(py-t)/sc,px>=l&&px<r&&py>=t&&py<b};}
