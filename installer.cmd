@echo off
setlocal
cd /d "%~dp0"
call build.cmd || exit /b 1
if not exist "dist\" (
    mkdir "dist" || exit /b 1
)
"third_party\nsis-3.11\makensis.exe" /V2 "installer\ObjCnt.nsi" || exit /b 1
echo Setup ready in dist\ObjCnt-Setup.exe
