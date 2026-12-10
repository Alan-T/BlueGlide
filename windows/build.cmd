@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
where cl.exe >nul 2>&1 || goto :tools
where rc.exe >nul 2>&1 || goto :tools
where link.exe >nul 2>&1 || goto :tools
if not exist "..\build\" mkdir "..\build"
if not exist "..\build\" goto :failed
rc.exe /nologo /fo "..\build\BlueGlide.res" "BlueGlide.rc" || goto :failed
cl.exe /nologo /TC /c /std:c17 /utf-8 /O2 /W3 /MT /FI"%~dp0msvc_compat.h" /Fo..\build\ "..\app\ui.c" "..\app\install.c" "entry.c" || goto :failed
link.exe /nologo /machine:x64 /subsystem:windows /manifest:no /incremental:no /dynamicbase /nxcompat /out:"..\build\BlueGlide.exe" "..\build\ui.obj" "..\build\install.obj" "..\build\entry.obj" "..\build\BlueGlide.res" kernel32.lib user32.lib gdi32.lib advapi32.lib shell32.lib || goto :failed
echo Built ..\build\BlueGlide.exe
popd
exit /b 0
:tools
echo Open an x64 Native Tools Command Prompt for Visual Studio 2022 with the Windows SDK installed.
:failed
echo Build failed. Check the first error above.
popd
exit /b 1
