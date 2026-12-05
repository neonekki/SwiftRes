@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto :nomsbuild
msbuild "%~dp0src\Cli\SwiftResCli.vcxproj" /p:Configuration=%1 /p:Platform=x64 /m /v:minimal /nologo
if errorlevel 1 exit /b 1
if /i "%1"=="release" (
  echo Built: %~dp0bin\x64\Release\SwiftResCli.exe
) else (
  echo Built: %~dp0bin\x64\Debug\SwiftResCli.exe
)
exit /b 0
:nomsbuild
echo Visual Studio build tools were not found.
exit /b 1