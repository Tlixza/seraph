@echo off
setlocal
pushd "%~dp0"
if not exist "runtime\WindowsTerminal.exe" goto local
if not exist "runtime\.portable" goto local
start "" "%CD%\runtime\WindowsTerminal.exe" -w new -F new-tab -p Seraph -d "%CD%" "%CD%\Seraph.exe" %*
popd
exit /b 0
:local
"%CD%\Seraph.exe" %*
popd

