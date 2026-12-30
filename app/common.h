#pragma once
#include "when.hpp"
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <mmsystem.h>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <functional>
#include <nlohmann/json.hpp>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
using std::min; using std::max; using json=nlohmann::json; using std::string; using std::wstring; using std::vector;
#define APP L"MAS"
#define ISLAND_CLASS L"MASIsland"
#define DASH_CLASS L"MASDash"
#define WM_RELOAD (WM_APP+1)
#define WM_TRAY (WM_APP+2)
#define WM_FRONT (WM_APP+3)
#define WM_MEDIA (WM_APP+4)
#define WM_VOL (WM_APP+5)
#define WM_SYS (WM_APP+6)
extern HINSTANCE g_inst; extern bool g_en; extern json D; extern HWND g_isl;
inline const wchar_t*L_(const wchar_t*a,const wchar_t*e){return g_en?e:a;}
wstring W(const string&); string U(const wstring&);
string S(const json&,const char*,const char*d=""); double N(const json&,const char*,double); bool B(const json&,const char*,bool);
const json&O(const json&,const char*); const json&cfg(const char*sec); // settings.<sec>
string dayStr(int off=0); int weekday(); string newId(); wstring dataDir();
json loadData(bool*first=nullptr); bool saveData(const json&); void applyOp(json&,const json&);
wstring exeDir(); wstring exePath(); bool startupOn(); void setStartup(bool);
bool sendJson(HWND,const json&); void openTarget(const wstring&); void launchDash(const string&go="");
bool mutate(json op); // from the background process: forwards to the open app, or writes directly
json*findBy(json&arr,const string&id); bool mineT(const json&t); bool isToday(const json&t); vector<json> todayTasks(); bool habitDue(const json&h,int wd); double habitVal(const json&h);
// prayer: minutes of day, Saudi time. order: fajr sunrise dhuhr asr maghrib isha
struct Pray{int t[6];int hy,hm,hd;}; Pray prayFor(int dayOff); int saudiMin(int*sec=nullptr); struct NextP{int i;int at;int left;bool tomorrow;}; NextP nextPray();
extern const wchar_t*P_AR[6];extern const wchar_t*P_EN[6];inline const wchar_t*pname(int i){return g_en?P_EN[i]:P_AR[i];}
wstring hm12(int m);const wchar_t*ampm(int m); wstring gregText(bool wd); wstring hijriText(); extern const wchar_t*HM_AR[12];
struct Cmd{int k;wstring title,sub;json arg;}; // 0 task 1 focus 2 note 3 calc 4 open 5 shortcut 6 volume
vector<Cmd> parseCmd(const wstring&);
void sound(const char*name,bool force=false);
int runBackground(bool openDash); int runDash(const string&go);int runPick(const string&why);
void widgetsSync(); void widgetsTick(); void widgetsClose(); void widgetsHide(bool); void widgetsFront();
// rn rounds of wm minutes with bm between them and lm after the last (rn=0: one plain session). A break starts by itself; a round waits for the user (wait)
struct FocusS{bool on=false,brk=false,paused=false,wait=false,open=false;ULONGLONG end=0,left=0;int min=25,rn=0,ri=0,wm=25,bm=5,lm=0;string task,habit;}; extern FocusS fx;
void fxRounds(int n,int w,int b,int l,const string&task="",const string&habit="");int fxTurn();void fxSkip();void fxMore(int m);json fxJson();inline bool fxBusy(){return fx.on&&!fx.brk&&!fx.wait;}
wstring themeIcon(const json&settings);DWORD themeBg(const json&settings);bool themeDark(const json&settings);
void fxOpen(const string&task);void fxPush();void playTask(const string&id);void stopFocus();bool openT(const json&t);int dayGrp(const json&t);bool onDay(const json&t,const string&d);int subsLeft(const string&id);double unixNow();double projProg(const string&id);wstring minsTx(int m); // fxLeft() is the time gone so far when the session is an open one
ULONGLONG fxLeft(); double fxProg(); void fxStart(int min,const string&task="",const string&habit="",bool brk=false); void fxPause(); void fxStop();
wstring mmss(ULONGLONG ms);
// tasks of shared projects: needs = handing it in takes a file and the giver's approval, waits = handed in and not approved yet (same rules in sh.js)
bool needs(const json&t);bool waits(const json&t);bool deliver(const string&id); // deliver: true when finishing the task means handing it in
// files attached to them. id: 32 hex characters
#define FILE_MAX 26214400
wstring filesDir();wstring safeName(const string&n);wstring filePath(const string&id,const string&name);bool hexId(const string&s);json stageFile(const wstring&path);
// files the assistant made (mf.js). They are known by name only, and always inside the folder Made
wstring madePath(const string&name);bool openMade(const string&name);string saveMade(const string&name,const string&bytes);
string projColor(const json&t);wstring projName(const json&t); // of the task's project, empty when it has none
string descOf(const json&t); // its description on one line, cut, for a reminder
void toastEv(const wstring&t,int ms=2400,bool ok=true);
extern bool g_ending;bool winEnding();void bootLog(const char*what);void noteLine(const char*line);wstring cityName();
