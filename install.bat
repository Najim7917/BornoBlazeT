@echo off
rem Installs BornoBlazeT (run as Administrator).
setlocal
cd /d "%~dp0"
net session >nul 2>&1 || (echo Please right-click install.bat and choose "Run as administrator". & pause & exit /b 1)

set "DST64=%ProgramFiles%\BornoBlazeT"
set "DST32=%ProgramFiles(x86)%\BornoBlazeT"

if not exist dist\x64\BornoBlazeT.dll (echo dist\x64\BornoBlazeT.dll not found - run build.bat first. & pause & exit /b 1)

mkdir "%DST64%" 2>nul
copy /y dist\x64\BornoBlazeT.dll "%DST64%\" >nul || (echo Copy failed - is the old DLL in use? Sign out and try again. & pause & exit /b 1)
"%SystemRoot%\System32\regsvr32.exe" /s "%DST64%\BornoBlazeT.dll" || (echo 64-bit registration failed. & pause & exit /b 1)

if exist dist\x86\BornoBlazeT.dll (
  mkdir "%DST32%" 2>nul
  copy /y dist\x86\BornoBlazeT.dll "%DST32%\" >nul
  "%SystemRoot%\SysWOW64\regsvr32.exe" /s "%DST32%\BornoBlazeT.dll"
)

echo.
echo Installed. Now add it in Settings:
echo   Time ^& language ^> Language ^& region ^> Bangla (Bangladesh) ^> Language options ^> Add a keyboard ^> BornoBlazeT
echo Then switch with Win+Space.
pause
