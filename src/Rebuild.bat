@echo off
setlocal
set "CC=zig.exe"
if not "%~1"=="" set "CC=%~f1"
pushd "%~dp0.."
if not exist "build\art" mkdir "build\art" || goto failed
copy /y "art\original.jpg" "build\art\original.jpg" >nul || goto failed
"%CC%" c++ -std=c++17 -O3 -s -UNDEBUG -Wall -Wextra src\check.cpp -luser32 -lole32 -lwindowscodecs -o build\Check.exe || goto failed
"build\Check.exe" || goto failed
"%CC%" c++ -std=c++17 -O3 -s -DNDEBUG -Wall -Wextra src\main.cpp -luser32 -lole32 -lwindowscodecs -o build\Seraph.exe || goto failed
copy /y "build\Seraph.exe" "Seraph.exe" >nul || goto failed
popd
exit /b 0
:failed
echo Build failed. Use Zig 0.13.0 x64 and close Seraph before rebuilding.
popd
exit /b 1
