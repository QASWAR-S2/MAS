#pragma once
#include "common.h"
#define WM_AI (WM_APP+25)
// The accounts of the assistant and the way to them. The page (ai.js) holds the conversation; the sign-in and the key stay here, in ai.bin (encrypted for this Windows user), and never reach the page
void aiInit();void aiCmd(const json&);void aiDone(void*);void aiTick();
bool aiOn();   // the person has set up an account
void aiNotch(const json&); // in island.cpp: how the question asked in the notch stands
void aiWaiting(json&q);     // in island.cpp: a question typed in the notch before the page was there to take it, with the files that belong to it
// what the notch and the desktop widget both show: the last question, the answer as it comes, and what it changed. st: 0 nothing yet, 1 thinking, 2 writing, 3 answered, 4 did not work, 5 asks before deleting
struct AskC{string i;wstring t;bool u;string f;}; /* f: a file it made, opened instead of undone */ struct AskV{int st=0;wstring q,x,e,b,d;string act;vector<AskC> c;int more=0;bool stick=true;float h=0;};extern AskV an;
bool askRun();void askDo(wstring q,bool widget=false);void askHit(int k,const string&s=""); // k: 0 undo, 1 yes, 2 no, 3 stop, 4 open the window, 5 new, 6 the button of an error
vector<std::pair<wstring,wstring>> askTips(); // two things worth asking just now: what is shown, what is asked
void widgetsAsk(); // in widgets.cpp: the answer moved on
