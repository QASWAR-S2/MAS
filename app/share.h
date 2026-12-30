#pragma once
#include "common.h"
#define WM_SHARE (WM_APP+21)
std::string dpapi(bool on,const std::string&);void*webSession();
bool shInit(bool make=false); void shTick(); void shReload(); void shLocal(); void shCmd(const json&); void shDone(json*,bool file=false); void shSave();
void shApply(json&d,const json&op); void shEnd(json&d,const string&pid);
void dvApply(json&d,const json&op);void dvCmd(const json&); // the person's own devices, dev.hpp
bool shShow(const json&e); // in island.cpp: draws one sharing event; false while the notch is hidden
