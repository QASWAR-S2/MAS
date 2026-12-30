set -e
cd "$(dirname "$0")"
F="-std=c++20 -Os -municode -ffunction-sections -fdata-sections -fms-extensions -Iinc"
python3 updkey.py # the public half of the update key, or nothing: then there is no update feature in this build
for h in upd.h ver.h updkey.inc; do [ $h -nt upd.o ] && rm -f upd.o; done; for h in upd.h zone.hpp; do [ $h -nt island.o ] && rm -f island.o; done; [ ai.h -nt island.o ] && rm -f island.o ai.o
[ quotes.inc -nt island.o ] && rm -f island.o
[ dev.hpp -nt share.o ] || [ devcore.h -nt share.o ] && rm -f share.o
for f in common media notes pick gfx island widgets dash share cal upd ai; do [ $f.o -nt $f.cpp ] && [ $f.o -nt common.h ] && [ $f.o -nt gfx.h ] && [ $f.o -nt share.h ] && [ $f.o -nt cal.h ] && [ $f.o -nt ics.h ] || x86_64-w64-mingw32-g++ $F -c $f.cpp -o $f.o & while [ $(jobs -rp | wc -l) -ge 2 ]; do wait -n; done; done; wait
# MAS-Phone.exe needs Microsoft's C++/WinRT headers: pip download winrt-sdk, unzip next to this folder as winrt-sdk
WR=${WINRT:-winrt-sdk/cppwinrt}
[ MAS-Phone.exe -nt phone.cpp ] || { x86_64-w64-mingw32-windres phone.rc -O coff -o phone.res; x86_64-w64-mingw32-g++ -std=c++20 -fcoroutines -Os -municode -mwindows -static -s -fpermissive -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--dynamicbase,--nxcompat,--high-entropy-va -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DUNICODE -D_UNICODE -DNOMINMAX -Iinc -ffile-prefix-map=$WR=cppwinrt -isystem $WR phone.cpp phone.res -o MAS-Phone.exe -lole32 -loleaut32 -luuid -lshell32 -lwinhttp -lruntimeobject; }
x86_64-w64-mingw32-windres app.rc -O coff -o app.res
x86_64-w64-mingw32-g++ -s -municode -mwindows -static -Wl,--gc-sections -Wl,--dynamicbase,--nxcompat,--high-entropy-va common.o media.o notes.o pick.o gfx.o island.o widgets.o dash.o share.o cal.o upd.o ai.o app.res -o MAS.exe -ld2d1 -ldwrite -ldwmapi -lcomctl32 -lcomdlg32 -lshell32 -lole32 -loleaut32 -luuid -lgdi32 -ladvapi32 -lwinmm -lruntimeobject -lwindowscodecs -lpropsys -lcrypt32 -lbcrypt -lwinhttp -lsecur32 -lws2_32
ls -la MAS.exe
