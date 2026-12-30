#pragma once
#include "common.h"
#include "ics.h"
#define WM_CAL (WM_APP+23)
// calendars the user follows by their private iCal link. The link and the events live encrypted in cal.bin, never in data.json
void calInit();void calTick();void calCmd(const json&);void calDone(void*);
long long calNow();long long calDayNo(const string&iso);
vector<CalEv> calDay(long long day);int calGen();json calOut();bool calKnown(const string&id);void calFar(const string&id,const json&ev); // for the person's other devices: what this PC follows, and what another PC follows
string calColor(const string&cal);
bool dayBrief(long long day,string&title,string&body); // the day in one line and what comes first; false when there is nothing on it. brief() in ai.js is the same, word for word
wstring calTime(long long m);
void calAlert(const CalEv&e,int min); // in island.cpp
void calAgain(); // the list of calendars in the data changed
