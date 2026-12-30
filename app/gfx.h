#pragma once
#include "common.h"
#include <d2d1.h>
#include <dwrite_3.h>
struct Col{float r,g,b,a;};
inline Col hex(DWORD c,float a=1){return{(c>>16&255)/255.f,(c>>8&255)/255.f,(c&255)/255.f,a};} Col hexs(const string&s,Col d);
inline Col mix(Col a,Col b,float t){return{a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t,a.a+(b.a-a.a)*t};}
static const Col WHITE{1,1,1,1},DIM_{.63f,.63f,.66f,1},ORANGE{1,.624f,.04f,1},GREEN{.19f,.82f,.345f,1},MINT{.37f,.88f,.63f,1},SKY{.373f,.706f,1,1},LAV{.56f,.66f,1,1},YEL{1,.84f,.04f,1},INKK{.08f,.07f,.06f,1};
enum Ic{I_SEARCH,I_CHECK,I_MOON,I_TIMER,I_MUSIC,I_TRAY,I_APP,I_PIN,I_PLAY,I_PAUSE,I_NEXT,I_PREV,I_STOP,I_VOL,I_MUTE,I_BELL,I_LINK,I_MIC,I_DOWN,I_X,I_PLUS,I_TICK,I_HEAD,I_BOLT,I_SUN,I_CUP,I_CLIP,I_FOLDER,I_NOTE,I_FLAG,I_UP,I_GRID,I_EQ,I_WIFI,I_LAN,I_OFF,I_PHONE,I_HANG,I_CAL,I_ASK,I_SNIP};
struct Canvas{HDC mem=0;HBITMAP bmp=0;ID2D1DCRenderTarget*rt=0;ID2D1SolidColorBrush*br=0;int w=0,h=0;float sc=1;void*bits=0;bool make(int W,int H,float s);void free();};
extern Canvas*G;extern float GA; // current target, global alpha
bool gfxInit();void gfxTrim();
ID2D1Brush*col(Col c,float a=1);
enum{AL_R=0,AL_C=1,AL_L=2}; // physical alignment
void text(const wstring&,float x,float y,float w,float h,float size,int wt,int al,Col c,float a=1,int flags=0); // flags 1 strike 2 wrap 4 dhikr face 8 ruqaa
void textG(const wstring&,float x,float y,float w,float h,float size,int wt,int al,Col a,Col b,int flags=0); // vertical gradient fill
float measure(const wstring&,float size,int wt,int flags=0,float wrapW=0,float*outH=0);
void rr(float x,float y,float w,float h,float r,Col c,float a=1);void rrs(float x,float y,float w,float h,float r,Col c,float th,float a=1);void circ(float x,float y,float r,Col c,float a=1);void ring(float x,float y,float r,float th,double p,Col c,float track=.2f);
void line(float,float,float,float,Col,float w,float a=1);void icon(Ic,float cx,float cy,float s,Col c,float a=1);void check(float cx,float cy,float r,bool on,Col off,Col onc);
void squircle(float x,float y,float w,float h,float r,Col c,float a=1);
ID2D1PathGeometry*shapeGeo(float x,float y,float w,float h,float r,bool attached,float ear);
void poly(const vector<D2D1_POINT_2F>&,Col,float w,float a=1);
void glow(ID2D1Geometry*,float cx,float cy,float rx,float ry,Col c,float a);
bool present(HWND,Canvas&,int alpha=255);
struct Spring{double x=0,v=0,to=0;void set(double t){to=t;}bool step(double dt,double k,double c){for(int i=0;i<4;i++){double a=k*(to-x)-c*v;v+=a*dt/4;x+=v*dt/4;}if(fabs(to-x)<.06&&fabs(v)<1.2){x=to;v=0;return false;}return true;}void snap(){x=to;v=0;}};
