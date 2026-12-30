@echo off
setlocal DisableDelayedExpansion
chcp 65001 >nul
title Gmod-lilToon 一键转换
set "LILTOON_EXE=%~dp0liltoon-vcs.exe"
if not exist "%LILTOON_EXE%" goto missing
if not "%~2"=="" goto multiple
if "%~1"=="" goto select
"%LILTOON_EXE%" --quick "%~f1"
goto finish

:select
echo 请选择含 materials 的模型目录、materials 本身或其中的子目录。
echo 下次也可以把文件夹、VMT 或 VCS 拖到本脚本上。
powershell.exe -NoLogo -NoProfile -STA -Command "$d = (New-Object -ComObject Shell.Application).BrowseForFolder(0, '选择模型或材质目录', 0x51); if (!$d) { exit 2 }; & $env:LILTOON_EXE --quick $d.Self.Path; exit $LASTEXITCODE"
if errorlevel 3 goto finish
if errorlevel 2 exit /b 0

:finish
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" echo 转换未完成，请查看上面的提示。
echo.
pause
exit /b %RC%

:missing
echo 找不到 liltoon-vcs.exe，请先完整解压作者工具包，把脚本与程序放在同一目录。
pause
exit /b 1

:multiple
echo 每次请拖入一个文件或一个目录。批量转换时请拖入它们共同的文件夹。
pause
exit /b 1
