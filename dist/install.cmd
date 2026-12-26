@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
rem Installs VideoWallScreenSaver.scr for all users (%SystemRoot%\System32) and activates it
rem for the current user. Administrator rights are requested for the copy only.
setlocal EnableExtensions
set "NAME=VideoWallScreenSaver"
rem Own path for the elevation request (read by PowerShell from the environment: safe with any characters)
set "SELF=%~f0"
set "SRC=%~dp0%NAME%.scr"
if not exist "%SRC%" if exist "%~dp0x64\%NAME%.scr" set "SRC=%~dp0x64\%NAME%.scr"

rem 64-bit system folder, also when this script runs in a 32-bit process
set "SYSDIR=%SystemRoot%\System32"
if defined PROCESSOR_ARCHITEW6432 set "SYSDIR=%SystemRoot%\Sysnative"
set "TARGET=%SYSDIR%\%NAME%.scr"

if /i "%~1"=="/elevated" goto :elevated

echo FixSomeBits VideoWallScreenSaver - installation
echo.
if not exist "%SRC%" (
    echo ERROR: %NAME%.scr was not found next to this script.
    goto :failed
)
if /i "%PROCESSOR_ARCHITECTURE%"=="x86" if not defined PROCESSOR_ARCHITEW6432 (
    echo ERROR: this screen saver needs a 64-bit Windows.
    goto :failed
)
call :closeopen
if errorlevel 1 goto :failed

fltmc >nul 2>&1
if not errorlevel 1 (
    call :docopy
    goto :verify
)
echo Administrator rights are needed to copy the screen saver to %SystemRoot%\System32.
powershell -NoProfile -ExecutionPolicy Bypass -Command "try { $p = Start-Process -FilePath $env:ComSpec -ArgumentList '/c','call',('\"' + $env:SELF + '\"'),'/elevated' -Verb RunAs -Wait -PassThru; exit $p.ExitCode } catch { exit 1223 }" >nul 2>&1

:verify
rem Check the result instead of relying on exit codes.
for %%A in ("%SRC%") do set "SRCINFO=%%~zA %%~tA"
set "DSTINFO="
if exist "%TARGET%" for %%A in ("%TARGET%") do set "DSTINFO=%%~zA %%~tA"
if not "%SRCINFO%"=="%DSTINFO%" (
    echo ERROR: %SystemRoot%\System32\%NAME%.scr is missing or differs from the file in this folder.
    echo        Was the request for administrator rights cancelled?
    goto :failed
)

rem Activate the screen saver for the current user.
reg add "HKCU\Control Panel\Desktop" /v SCRNSAVE.EXE /t REG_SZ /d "%SystemRoot%\System32\%NAME%.scr" /f >nul
reg add "HKCU\Control Panel\Desktop" /v ScreenSaveActive /t REG_SZ /d 1 /f >nul
echo Installed: %SystemRoot%\System32\%NAME%.scr
echo The screen saver is now active for the current user.

set "VLCDIR=%ProgramFiles%\VideoLAN\VLC"
if defined ProgramW6432 set "VLCDIR=%ProgramW6432%\VideoLAN\VLC"
if not exist "%VLCDIR%\libvlc.dll" (
    echo.
    echo Note: VLC media player ^(64-bit^) was not found. Webcam images work without it,
    echo       videos, streams and RTSP cameras need it: https://www.videolan.org/vlc/
    set "NOVLC=1"
)
echo.
echo Opening the Windows screen saver settings ...
rem "start" does not wait until the dialog is closed. /d: otherwise the dialog would keep
rem this folder in use (as its working directory), so that it could not be deleted.
start "" /d "%SystemRoot%" control.exe desk.cpl,,@screensaver
rem Keep this window open only if there is something to read.
if defined NOVLC (
    echo.
    pause
)
exit /b 0

:elevated
call :docopy
if errorlevel 1 (
    echo ERROR: could not copy %NAME%.scr to %SYSDIR%.
    pause
    exit /b 1
)
exit /b 0

:docopy
rem Remove leftovers of earlier updates. A copy that is still running (e.g. for another user)
rem cannot be overwritten, but it can be renamed.
del /f /q "%SYSDIR%\%NAME%.scr.*.old" >nul 2>&1
if exist "%TARGET%" del /f /q "%TARGET%" >nul 2>&1
if exist "%TARGET%" move /y "%TARGET%" "%TARGET%.%RANDOM%.old" >nul 2>&1
copy /y "%SRC%" "%TARGET%" >nul
exit /b %errorlevel%

rem ---------------------------------------------------------------------------
rem Closes the Windows screen saver settings and a running %NAME%
rem (also its preview or settings window), after asking. Otherwise the file is in
rem use, and the Windows dialog would show the old version and save old choices.
rem Returns 1 if they are still open.
rem ---------------------------------------------------------------------------
:closeopen
set "PSFIND=$n = $env:NAME + '.scr'; $sid = (Get-Process -Id $PID).SessionId; function GetOpen { Get-CimInstance Win32_Process -ErrorAction SilentlyContinue | Where-Object { $_.SessionId -eq $sid -and ($_.Name -eq $n -or ($_.Name -eq 'rundll32.exe' -and $_.CommandLine -match 'desk\.cpl.*(screensaver|,1\s*$)')) } }"
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "%PSFIND%; $p = @(GetOpen); if ($p.Count -eq 0) { exit 0 }; 'Still open:'; $p | ForEach-Object { if ($_.Name -eq 'rundll32.exe') { '  - Windows screen saver settings' } else { '  - ' + $env:NAME } } | Select-Object -Unique; exit 10" 2>nul
if not "%errorlevel%"=="10" exit /b 0
choice /c YN /m "Close and continue"
if errorlevel 2 (
    echo Cancelled. Nothing was changed.
    exit /b 1
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "%PSFIND%; foreach ($i in 1..3) { $p = @(GetOpen | Sort-Object { $_.Name -eq 'rundll32.exe' }); if ($p.Count -eq 0) { exit 0 }; foreach ($x in $p) { $q = Get-Process -Id $x.ProcessId -ErrorAction SilentlyContinue; if ($q) { if ($q.CloseMainWindow()) { [void]$q.WaitForExit(2000) }; if (-not $q.HasExited) { Stop-Process -InputObject $q -Force -ErrorAction SilentlyContinue; [void]$q.WaitForExit(2000) } } }; Start-Sleep -Milliseconds 300 }; if (@(GetOpen).Count) { exit 10 }" >nul 2>&1
if "%errorlevel%"=="10" (
    echo ERROR: they could not be closed. Please close them and run this script again.
    exit /b 1
)
echo.
exit /b 0

:failed
echo.
pause
exit /b 1
