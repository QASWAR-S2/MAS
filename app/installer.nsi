Target amd64-unicode
Unicode true
!include MUI2.nsh
!include FileFunc.nsh
!include LogicLib.nsh
!searchparse /file ver.h `#define MAS_VER "` VER `"`
VIProductVersion "${VER}.0"
VIAddVersionKey /LANG=0 "ProductName" "MAS"
VIAddVersionKey /LANG=0 "FileDescription" "MAS Setup"
VIAddVersionKey /LANG=0 "FileVersion" "${VER}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VER}"
VIAddVersionKey /LANG=0 "LegalCopyright" ""
Name "ماس"
OutFile "MAS-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\MAS"
RequestExecutionLevel user
ManifestDPIAware true
SetCompressor /SOLID lzma
Icon app.ico
UninstallIcon app.ico
!define MUI_ICON app.ico
!define MUI_WELCOMEFINISHPAGE_BITMAP side.bmp
!define MUI_UNICON app.ico
!define MUI_WELCOMEPAGE_TITLE "تثبيت ماس"
!define MUI_WELCOMEPAGE_TEXT "يتثبت لحسابك فقط وبدون صلاحيات مدير. التثبيت نفسه ما يحتاج إنترنت.$\r$\n$\r$\nالتشغيل مع ويندوز وتتبع التطبيقات متوقفة إلى أن تختارها بنفسك من الإعدادات."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\MAS.exe"
!define MUI_FINISHPAGE_RUN_TEXT "شغّل ماس الآن"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Arabic"
; /UPDATE: started by MAS itself (upd.cpp). /APP: its window was open, so it comes back open
Var upd
Var app
Var shut
Function .onInit
 ${GetParameters} $R0
 ClearErrors
 ${GetOptions} $R0 "/UPDATE" $R1
 IfErrors +2
 StrCpy $upd 1
 ClearErrors
 ${GetOptions} $R0 "/APP" $R1
 IfErrors +2
 StrCpy $app 1
 ClearErrors
FunctionEnd
Function wake
 ${If} $upd == 1
 ${OrIf} $shut == 1
  Exec '"$INSTDIR\MAS.exe" --startup'
  ${If} $app == 1
   Sleep 900
   Exec '"$INSTDIR\MAS.exe" --app'
  ${EndIf}
 ${EndIf}
FunctionEnd
; one file from the side folder into its place, in one step: at every moment there is a whole file there, the old or the new
!macro PUT F
 System::Call 'kernel32::MoveFileExW(w "$INSTDIR\new\${F}", w "$INSTDIR\${F}", i 9) i.r0'
 ${If} $0 == 0
  StrCpy $2 1
 ${EndIf}
!macroend
; can it be written to, or is it still running?
!macro FREE F
 ${If} ${FileExists} "$INSTDIR\${F}"
  System::Call 'kernel32::CreateFileW(w "$INSTDIR\${F}", i 0x40000000, i 0, p 0, i 3, i 0, p 0) p.r0'
  ${If} $0 == -1
   StrCpy $2 1
  ${Else}
   System::Call 'kernel32::CloseHandle(p r0)'
  ${EndIf}
 ${EndIf}
!macroend
Section
 ; everything is unpacked beside the old files first, while MAS still runs. If this stops half way, nothing has changed
 RMDir /r "$INSTDIR\new"
 ClearErrors
 SetOutPath "$INSTDIR\new"
 File MAS.exe
 File WebView2Loader.dll
 File MAS-Phone.exe
 File MAS.msix
 File MAS.cer
 File brand\StoreLogo.png
 File brand\Square150x150Logo.png
 File brand\Square44x44Logo.png
 File *.ttf
 File OFL.txt
 File THIRD-PARTY.txt
 File LICENSE.txt
 File OFL-ArefRuqaa.txt
 SetOutPath $INSTDIR
 IfErrors bad
 ${If} ${FileExists} "$INSTDIR\MAS.exe"
  FindWindow $0 "MASIsland"
  ${If} $0 != 0
   StrCpy $shut 1
  ${EndIf}
  ExecWait '"$INSTDIR\MAS.exe" --quit'
  ${ForEach} $1 1 40 + 1
   StrCpy $2 0
   !insertmacro FREE MAS.exe
   !insertmacro FREE MAS-Phone.exe
   !insertmacro FREE WebView2Loader.dll
   ${If} $2 == 0
    ${Break}
   ${EndIf}
   Sleep 300
  ${Next}
  StrCmp $2 0 0 bad
 ${EndIf}
 StrCpy $2 0
 !insertmacro PUT WebView2Loader.dll
 !insertmacro PUT MAS-Phone.exe
 !insertmacro PUT MAS.msix
 !insertmacro PUT MAS.cer
 !insertmacro PUT StoreLogo.png
 !insertmacro PUT Square150x150Logo.png
 !insertmacro PUT Square44x44Logo.png
 !insertmacro PUT IBMPlexSansArabic-Regular.ttf
 !insertmacro PUT IBMPlexSansArabic-Medium.ttf
 !insertmacro PUT IBMPlexSansArabic-SemiBold.ttf
 !insertmacro PUT IBMPlexSansArabic-Bold.ttf
 !insertmacro PUT ArefRuqaa-Bold.ttf
 !insertmacro PUT OFL.txt
 !insertmacro PUT THIRD-PARTY.txt
 !insertmacro PUT LICENSE.txt
 !insertmacro PUT OFL-ArefRuqaa.txt
 StrCmp $2 0 0 bad
 !insertmacro PUT MAS.exe
 StrCmp $2 0 done bad
 bad:
 RMDir /r "$INSTDIR\new"
 IfSilent +2
 MessageBox MB_OK|MB_ICONEXCLAMATION|MB_RIGHT|MB_RTLREADING "ما اكتمل التثبيت. إذا عندك ماس من قبل فهو باقي وشغال مثل ما هو.$\r$\nاقفل ماس من جنب الساعة، تأكد من مساحة القرص، وجرب مرة ثانية."
 ${If} ${FileExists} "$INSTDIR\MAS.exe"
  Call wake
 ${EndIf}
 SetErrorLevel 2
 Quit
 done:
 RMDir "$INSTDIR\new"
 CreateShortcut "$SMPROGRAMS\MAS.lnk" "$INSTDIR\MAS.exe"
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 WriteRegStr HKCU "Software\Classes\mas" "" "URL:MAS"
 WriteRegStr HKCU "Software\Classes\mas" "URL Protocol" ""
 WriteRegStr HKCU "Software\Classes\mas\shell\open\command" "" '"$INSTDIR\MAS.exe" "%1"'
 !define U "Software\Microsoft\Windows\CurrentVersion\Uninstall\MAS"
 WriteRegStr HKCU "${U}" DisplayName "ماس (MAS)"
 WriteRegStr HKCU "${U}" DisplayIcon "$INSTDIR\MAS.exe"
 WriteRegStr HKCU "${U}" DisplayVersion "${VER}"
 WriteRegStr HKCU "${U}" UninstallString '"$INSTDIR\Uninstall.exe"'
 WriteRegDWORD HKCU "${U}" NoModify 1
 WriteRegDWORD HKCU "${U}" NoRepair 1
 ${If} $upd == 1
  Call wake
 ${EndIf}
SectionEnd
Section Uninstall
 ExecWait '"$INSTDIR\MAS.exe" --quit'
 Sleep 1500
 ExecWait '"$INSTDIR\MAS.exe" --forget'
 DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "MAS"
 DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\MAS"
 DeleteRegKey HKCU "Software\Classes\mas"
 Delete "$SMPROGRAMS\MAS.lnk"
 Delete "$INSTDIR\MAS.exe"
 Delete "$INSTDIR\WebView2Loader.dll"
 Delete "$INSTDIR\MAS-Phone.exe"
 Delete "$INSTDIR\MAS.msix"
 Delete "$INSTDIR\MAS.cer"
 Delete "$INSTDIR\StoreLogo.png"
 Delete "$INSTDIR\Square150x150Logo.png"
 Delete "$INSTDIR\Square44x44Logo.png"
 Delete "$INSTDIR\IBMPlexSansArabic-*.ttf"
 Delete "$INSTDIR\ArefRuqaa-Bold.ttf"
 Delete "$INSTDIR\OFL.txt"
 Delete "$INSTDIR\THIRD-PARTY.txt"
 Delete "$INSTDIR\LICENSE.txt"
 Delete "$INSTDIR\OFL-ArefRuqaa.txt"
 Delete "$INSTDIR\Uninstall.exe"
 RMDir /r "$INSTDIR\new"
 RMDir "$INSTDIR"
 RMDir /r "$LOCALAPPDATA\MAS\WebView"
 RMDir /r "$LOCALAPPDATA\MAS\Update"
 Delete "$LOCALAPPDATA\MAS\update.json"
SectionEnd
