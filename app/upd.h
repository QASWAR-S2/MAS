#pragma once
#include "common.h"
#include "ver.h"
#define WM_UPD (WM_APP+24)
// A newer MAS from the download folder on GitHub: a small signed note says what is there. Nothing is fetched beyond the note, and nothing is run, without a press
void updInit();void updTick();void updCmd(const json&);void updDone(void*);
bool updAt(); // the file is here and only waits
bool updQuiet();void updEv(int v,const wstring&a,const wstring&b); // in island.cpp: nothing is going on that must not be disturbed; one event of the update. v: -7 there is one, -8 a session is running, -9 on its way, -10 done, 0 a line of text, 1 take the event away
