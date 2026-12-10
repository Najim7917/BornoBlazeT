@echo off
rem Builds BornoBlazeT.dll for 64-bit and 32-bit apps.
rem Needs: Visual Studio 2022 (or Build Tools) with "Desktop development with C++", and CMake.
rem Run from "x64 Native Tools Command Prompt for VS" or any prompt where cmake works.
setlocal
cd /d "%~dp0"

cmake -S . -B build\x64 -A x64 || goto :fail
cmake --build build\x64 --config Release || goto :fail
cmake -S . -B build\x86 -A Win32 || goto :fail
cmake --build build\x86 --config Release || goto :fail

if not exist dist\x64 mkdir dist\x64
if not exist dist\x86 mkdir dist\x86
copy /y build\x64\Release\BornoBlazeT.dll dist\x64\ >nul
copy /y build\x86\Release\BornoBlazeT.dll dist\x86\ >nul
echo.
echo Done. Next: right-click install.bat ^> Run as administrator
exit /b 0
:fail
echo BUILD FAILED
exit /b 1
