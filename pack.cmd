@echo off
rem Packs bin\x64\Release into the single download dist\SwiftRes.exe. Called by build.cmd inside a VS build environment.
setlocal enabledelayedexpansion
pushd "%~dp0"
set "BIN=bin\x64\Release"
set "OBJ=obj\Launcher"
if not exist %OBJ% mkdir %OBJ%
if not exist dist mkdir dist
type nul > %OBJ%\files.rc
type nul > %OBJ%\files.inc
set ID=1000
for %%F in (SwiftRes.exe SwiftResCli.exe SwiftRes.pri App.xbf MainWindow.xbf Microsoft.WindowsAppRuntime.Bootstrap.dll) do call :add "%%F" || goto :failed
for %%F in (%BIN%\icons\*) do call :add "icons\%%~nxF" || goto :failed

rc /nologo /i "%OBJ%" /fo "%OBJ%\Launcher.res" src\Launcher\Launcher.rc || goto :failed
cl /nologo /std:c++20 /EHsc /W4 /O1 /MT /utf-8 /DUNICODE /D_UNICODE /I "%OBJ%" /Fo"%OBJ%\\" /Fe"dist\SwiftRes.exe" src\Launcher\main.cpp "%OBJ%\Launcher.res" ^
  /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTUAC:"level='asInvoker' uiAccess='false'" user32.lib shell32.lib ole32.lib || goto :failed
popd
exit /b 0

:add
if not exist "%BIN%\%~1" echo Missing %BIN%\%~1& exit /b 1
set /a ID+=1
set "REL=%~1"
>>%OBJ%\files.rc echo !ID! RCDATA "%BIN:\=\\%\\!REL:\=\\!"
>>%OBJ%\files.inc echo { !ID!, L"!REL:\=\\!" },
exit /b 0

:failed
popd
exit /b 1
