@echo off
setlocal
cd /d "%~dp0"
msbuild ObjCnt.sln /p:Configuration=Release /p:Platform=Win32 || exit /b 1
bin\Release\ObjTests.exe || exit /b 1
copy /Y README.md bin\Release\ >nul || exit /b 1
echo Run bin\Release\ObjCnt.exe
