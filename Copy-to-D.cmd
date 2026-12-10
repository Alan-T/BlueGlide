@echo off
setlocal EnableExtensions DisableDelayedExpansion
chcp 65001 >nul
set "target=D:\github\BlueGlide"
for %%G in ("%~dp0.") do set "src=%%~fG"
if /i "%src%"=="%target%" (
    echo 源码已位于 %target%
    goto :ok
)
if not exist "D:\" (
    echo 找不到 D 盘，请将 BlueGlide 文件夹手动复制到项目目录。
    goto :fail
)
if exist "%target%" (
    echo 已有 %target%，未覆盖任何文件。请手动合并需要的更改。
    goto :fail
)
if not exist "%src%\app\ui.c" goto :incomplete
if not exist "%src%\app\install.c" goto :incomplete
if not exist "%src%\windows\build.cmd" goto :incomplete
if not exist "%src%\Cursors\Arrow.cur" goto :incomplete
if not exist "%src%\Light\Arrow.cur" goto :incomplete
mkdir "%target%" || goto :fail
"%SystemRoot%\System32\robocopy.exe" "%src%" "%target%" /E /XJ /R:1 /W:1 /XC /XN /XO /XD .git .vs build __pycache__ resource-check /XF *.exe *.obj *.syso *.o *.pyc
if errorlevel 8 (
    echo 部分文件没有复制成功，请检查上方信息。目标目录已保留。
    goto :fail
)
echo 源码已复制到 %target%
:ok
pause
exit /b 0
:incomplete
echo 请先完整解压源码压缩包。
:fail
pause
exit /b 1
