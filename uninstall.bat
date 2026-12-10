@echo off
rem Removes BornoBlazeT (run as Administrator).
setlocal
net session >nul 2>&1 || (echo Please right-click uninstall.bat and choose "Run as administrator". & pause & exit /b 1)
"%SystemRoot%\System32\regsvr32.exe" /s /u "%ProgramFiles%\BornoBlazeT\BornoBlazeT.dll"
if exist "%ProgramFiles(x86)%\BornoBlazeT\BornoBlazeT.dll" "%SystemRoot%\SysWOW64\regsvr32.exe" /s /u "%ProgramFiles(x86)%\BornoBlazeT\BornoBlazeT.dll"
rem The DLL may stay locked until you sign out; delete the folders then if this fails.
rmdir /s /q "%ProgramFiles%\BornoBlazeT" 2>nul
rmdir /s /q "%ProgramFiles(x86)%\BornoBlazeT" 2>nul
echo Removed. Sign out / sign in to finish.
pause
