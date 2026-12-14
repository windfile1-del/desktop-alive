@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist build mkdir build
if errorlevel 1 goto failed
rc /nologo /fo build\lifecycle.res lifecycle.rc
if errorlevel 1 goto failed
pushd build || goto failed
cl /nologo /std:c11 /W4 /WX /D_WIN32_WINNT=0x0A00 /DWINVER=0x0A00 /DNTDDI_VERSION=0x0A000003 /O2 ..\main.c ..\policy.c ..\self_test.c ..\probe.c ..\host.c lifecycle.res /Fe:lifecycle.exe /link /MANIFEST:NO user32.lib gdi32.lib advapi32.lib dwmapi.lib
if errorlevel 1 goto buildfailed
.\lifecycle.exe --self-test
if errorlevel 1 goto buildfailed
popd
popd
exit /b 0

:buildfailed
popd
:failed
popd
exit /b 1
