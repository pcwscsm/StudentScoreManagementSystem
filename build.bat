@echo off
setlocal
cd /d "%~dp0"

rem Fix possibly broken PATH inherited from the launching environment
set "PATH=C:\WINDOWS;C:\WINDOWS\System32;C:\WINDOWS\System32\Wbem;C:\WINDOWS\System32\WindowsPowerShell\v1.0\;%PATH%"

if not exist obj mkdir obj

set "VSVARS=D:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat"
if not exist "%VSVARS%" (
    echo [ERROR] VsDevCmd.bat not found. Edit build.bat and set your Visual Studio path.
    exit /b 1
)

call "%VSVARS%" -arch=x64 -host_arch=x64 >nul 2>&1
if errorlevel 1 (
    echo [ERROR] VsDevCmd failed.
    exit /b 1
)

cl /nologo /utf-8 /std:c++17 /EHsc /W3 /DUNICODE /D_UNICODE src\*.cpp /Foobj\ /Fe:ScoreSystem.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comctl32.lib comdlg32.lib shell32.lib shlwapi.lib ole32.lib
if errorlevel 1 (
    echo [ERROR] Compilation failed. See messages above.
    exit /b 1
)

echo.
echo Build OK: %~dp0ScoreSystem.exe
echo Self-test: run "ScoreSystem.exe --selftest" then read selftest_report.txt
echo UI test:   run "ScoreSystem.exe --uitest"   then read uitest_report.txt
