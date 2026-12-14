@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist build\ mkdir build
if not exist build\ goto fail
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /utf-8 /Fobuild\ /Febuild\desktop-alive-shell.exe probe.cpp self_test.cpp windows.cpp /link ole32.lib oleaut32.lib shell32.lib user32.lib uuid.lib
if errorlevel 1 goto fail
build\desktop-alive-shell.exe --self-test
if errorlevel 1 goto fail
popd
exit /b 0
:fail
popd
exit /b 1
