@echo off
setlocal
set "CC=zig.exe"
if not "%~1"=="" set "CC=%~f1"
pushd "%~dp0.."
if not exist "build\art" mkdir "build\art" || goto failed
copy /y "art\original.jpg" "build\art\original.jpg" >nul || goto failed
"%CC%" c++ -std=c++17 -O3 -s -DNDEBUG -Wall -Wextra film\portrait.cpp -luser32 -lole32 -lwindowscodecs -o build\Portrait.exe || goto failed
"build\Portrait.exe" || goto failed
popd
exit /b 0
:failed
echo Portrait build failed. Check the artwork and Zig 0.13.0 x64.
popd
exit /b 1
