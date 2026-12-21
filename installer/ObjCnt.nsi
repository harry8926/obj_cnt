Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!define APPKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\ObjCnt"
!ifndef APP_EXE
!define APP_EXE "..\bin\Release\ObjCnt.exe"
!endif
!ifndef SETUP_EXE
!define SETUP_EXE "..\dist\ObjCnt-Setup.exe"
!endif
Name "ObjCnt"
OutFile "${SETUP_EXE}"
InstallDir "$LOCALAPPDATA\Programs\ObjCnt"
RequestExecutionLevel user
SetCompressor /SOLID lzma
SetCompressorDictSize 4
ShowInstDetails show
ShowUninstDetails show
!define MUI_ICON "..\app\ObjCnt.ico"
!define MUI_UNICON "..\app\ObjCnt.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "Install ObjCnt for your Windows account. Close any running copy before continuing.$\r$\n$\r$\nTrain object types from images or video. The offline installer includes the YOLO11n model, camera libraries and an example clip."
!define MUI_FINISHPAGE_RUN "$INSTDIR\ObjCnt.exe"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Section "ObjCnt and offline detection" App
  SectionIn RO
  SetShellVarContext current
  SetOutPath "$INSTDIR"
  File "/oname=ObjCnt.exe" "${APP_EXE}"
  File "..\README.md"
  File "..\third_party\ai\vc_redist.x86.exe"
  SetOutPath "$INSTDIR\ai"
  File "..\third_party\ai\runtime\*.*"
  SetOutPath "$INSTDIR\licenses\ai"
  File "..\third_party\ai\licenses\*.*"
  SetOutPath "$INSTDIR"
  File /r "..\third_party\vlc\runtime\*.*"
  SetOutPath "$INSTDIR\licenses\vlc"
  File "..\third_party\vlc\licenses\*.*"
  SetOutPath "$INSTDIR\tests"
  File "..\tests\crossings.y4m"
  File "..\tests\examples.bmp"
  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$SMPROGRAMS\ObjCnt.lnk" "$INSTDIR\ObjCnt.exe"
  WriteRegStr HKCU "${APPKEY}" "DisplayName" "ObjCnt"
  WriteRegStr HKCU "${APPKEY}" "DisplayIcon" "$INSTDIR\ObjCnt.exe"
  WriteRegStr HKCU "${APPKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${APPKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKCU "${APPKEY}" "NoModify" 1
  WriteRegDWORD HKCU "${APPKEY}" "NoRepair" 1
SectionEnd

Section "Desktop shortcut" Desktop
  CreateShortcut "$DESKTOP\ObjCnt.lnk" "$INSTDIR\ObjCnt.exe"
SectionEnd

Section "Microsoft VC++ x86 runtime for YOLO" Runtime
  IfFileExists "$SYSDIR\msvcp140.dll" 0 installRuntime
  IfFileExists "$SYSDIR\vcruntime140.dll" 0 installRuntime
  IfFileExists "$SYSDIR\msvcp140_1.dll" runtimeDone installRuntime
  installRuntime:
    ClearErrors
    ExecWait '"$INSTDIR\vc_redist.x86.exe" /install /passive /norestart' $0
    IfErrors runtimeFailed
    StrCmp $0 0 runtimeDone
    StrCmp $0 1638 runtimeDone
    StrCmp $0 3010 0 runtimeFailed
    SetRebootFlag true
    Goto runtimeDone
  runtimeFailed:
    MessageBox MB_OK|MB_ICONEXCLAMATION "If YOLO cannot start, run vc_redist.x86.exe from the application folder." /SD IDOK
  runtimeDone:
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${Runtime} "Install the Microsoft runtime if missing. Windows may request administrator permission."
  !insertmacro MUI_DESCRIPTION_TEXT ${App} "Install the counter, video libraries, training image and sample clip."
  !insertmacro MUI_DESCRIPTION_TEXT ${Desktop} "Add ObjCnt to your desktop."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  SetShellVarContext current
  Delete "$SMPROGRAMS\ObjCnt.lnk"
  Delete "$DESKTOP\ObjCnt.lnk"
  Delete "$INSTDIR\ObjCnt.exe"
  Delete "$INSTDIR\libvlc.dll"
  Delete "$INSTDIR\libvlccore.dll"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\vc_redist.x86.exe"
  Delete "$INSTDIR\ai\yolo11n.onnx"
  Delete "$INSTDIR\ai\onnxruntime.dll"
  Delete "$INSTDIR\ai\onnxruntime_providers_shared.dll"
  RMDir "$INSTDIR\ai"
  RMDir /r "$INSTDIR\licenses\ai"
  Delete "$INSTDIR\tests\crossings.y4m"
  Delete "$INSTDIR\tests\examples.bmp"
  RMDir "$INSTDIR\tests"
  RMDir /r "$INSTDIR\plugins"
  RMDir /r "$INSTDIR\lua"
  RMDir /r "$INSTDIR\licenses\vlc"
  RMDir "$INSTDIR\licenses"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "${APPKEY}"
SectionEnd
