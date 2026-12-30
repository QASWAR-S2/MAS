#pragma once
#include <string>
// how long until something starts, or since it did, the way it is said on a reminder. min: whole minutes until the start, negative after it.
// k: 't' a task and 'l' a lecture (feminine in Arabic), 'e' an event. Word for word the same as whenTx() in core.js; test/when.py compares the two
inline std::wstring spanTx(int m,bool en){int h=m/60;m%=60;auto n=[](int x){return std::to_wstring(x);};
 if(en){std::wstring a=h?n(h)+(h==1?L" hour":L" hours"):L"",b=m||!h?n(m)+L" min":L"";return a+(h&&m?L" ":L"")+b;}
 std::wstring a=!h?L"":h==1?L"ساعة":h==2?L"ساعتين":n(h)+(h<11?L" ساعات":L" ساعة"),b=!m?L"":m==1?L"دقيقة":m==2?L"دقيقتين":n(m)+(m<11?L" دقايق":L" دقيقة");return a+(h&&m?L" و":L"")+b;}
inline std::wstring whenTx(char k,int min,bool en){bool f=k!='e';if(min>0)return en?L"Starts in "+spanTx(min,1):(f?L"تبدأ بعد ":L"يبدأ بعد ")+spanTx(min,0);if(min>-2)return en?L"Started just now":f?L"بدأت الحين":L"بدأ الحين";return en?L"Started "+spanTx(-min,1)+L" ago":(f?L"بدأت قبل ":L"بدأ قبل ")+spanTx(-min,0);}
