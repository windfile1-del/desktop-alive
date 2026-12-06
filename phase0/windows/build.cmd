@echo off
setlocal
pushd "%~dp0"
cl /nologo /std:c11 /W4 /WX /D_WIN32_WINNT=0x0A00 native_probe.c /link d3d11.lib dxgi.lib dxguid.lib user32.lib /OUT:desktop-alive-native-probe.exe
set CODE=%ERRORLEVEL%
popd
exit /b %CODE%
