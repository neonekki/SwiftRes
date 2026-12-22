@echo off
setlocal
set "CFG=%~1"
if "%CFG%"=="" set "CFG=Debug"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto :novs

echo Building SwiftResCli (%CFG%)...
msbuild "%~dp0src\Cli\SwiftResCli.vcxproj" /p:Configuration=%CFG% /p:Platform=x64 /m /v:minimal /nologo
if errorlevel 1 goto :failed

echo Building SwiftRes (%CFG%)...
msbuild "%~dp0src\App\SwiftRes.vcxproj" /restore /p:Configuration=%CFG% /p:Platform=x64 /m /v:minimal /nologo
if errorlevel 1 goto :failed

if /i not "%CFG%"=="Release" goto :built
echo Packing dist\SwiftRes.exe...
call "%~dp0pack.cmd"
if errorlevel 1 goto :failed

:built
echo.
echo Built:
echo   %~dp0bin\x64\%CFG%\SwiftResCli.exe
echo   %~dp0bin\x64\%CFG%\SwiftRes.exe
if /i "%CFG%"=="Release" echo   %~dp0dist\SwiftRes.exe  (the file to publish)
exit /b 0
:novs
echo Visual Studio build tools were not found.
exit /b 1
:failed
echo Build failed.
exit /b 1
