#pragma once
#include "common.h"
struct Media{bool have=false,playing=false;wstring title,artist;double pos=0,dur=0;ULONGLONG at=0;vector<DWORD> art;DWORD tint=0xff7a5c;size_t sum=0;}; // art: 128x128 premultiplied BGRA
struct SysEv{int k;wstring t;double v,w=0;}; // 1 power 2 headphones 3 mic on 4 mic off 5 download running 6 download finished 7 usage
void mediaStart(HWND);void mediaStop();void mediaCmd(int c,double v=0); // 0 toggle 1 next 2 prev 3 seek(sec)
float volGet();void volSet(float);bool volMuted();void volMute(bool);float volPeak(); int brightGet();void brightSet(int);
extern Media g_media;
bool thumbFile(const wstring&path,vector<DWORD>&out);bool savePng(HBITMAP,const wstring&path);
bool thumb(IUnknown*streamRef,Media&out); // fills out.art (128x128)
// notes.cpp: notifications of other apps through the official Windows listener
struct Note{unsigned id;wstring app,aumid,title,body;vector<DWORD> logo;};
#define WM_NOTE (WM_APP+7)
bool hasIdentity();int noteState();void notesStart(HWND);void notesEnable(bool);void notesStop(); // state: 0 not activated 1 running 2 blocked in Windows settings
void noteLog(const char*fmt,...);int noteSetup(bool on);int noteTrust(bool on);
