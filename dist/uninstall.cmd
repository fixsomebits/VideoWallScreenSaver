@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
rem Removes VideoWallScreenSaver.scr from %SystemRoot%\System32, deactivates it for the current
rem user (only if it is the active screen saver) and optionally deletes the settings.
setlocal EnableExtensions
set "NAME=VideoWallScreenSaver"
set "SYSDIR=%SystemRoot%\System32"
if defined PROCESSOR_ARCHITEW6432 set "SYSDIR=%SystemRoot%\Sysnative"
set "TARGET=%SYSDIR%\%NAME%.scr"

if /i "%~1"=="/elevated" goto :elevated

echo FixSomeBits VideoWallScreenSaver - uninstallation
echo.

rem 1. Deactivate it, but only if it is the active screen saver. Windows often stores the
rem    path in 8.3 form (e.g. VIDEOW~1.SCR), so the long file name is resolved first.
set "CUR="
for /f "tokens=2,*" %%A in ('reg query "HKCU\Control Panel\Desktop" /v SCRNSAVE.EXE 2^>nul ^| find /i "SCRNSAVE.EXE"') do set "CUR=%%B"
set "OURS="
if defined CUR (
    for %%F in ("%CUR%") do if /i "%%~nxF"=="%NAME%.scr" set "OURS=1"
    if exist "%CUR%" for /f "delims=" %%L in ('dir /b "%CUR%" 2^>nul') do if /i "%%L"=="%NAME%.scr" set "OURS=1"
)
if defined OURS (
    reg delete "HKCU\Control Panel\Desktop" /v SCRNSAVE.EXE /f >nul 2>&1
    echo Screen saver deactivated for the current user.
) else (
    echo The active screen saver is not %NAME% - left unchanged.
)

rem 2. Remove the file from the system folder (administrator rights needed).
if exist "%TARGET%" (
    fltmc >nul 2>&1
    if not errorlevel 1 (
        call :dodelete
    ) else (
        echo Administrator rights are needed to remove the file from %SystemRoot%\System32.
        powershell -NoProfile -ExecutionPolicy Bypass -Command "try { $p = Start-Process -FilePath $env:ComSpec -ArgumentList '/c','call','\"%~f0\"','/elevated' -Verb RunAs -Wait -PassThru; exit $p.ExitCode } catch { exit 1223 }" >nul 2>&1
    )
)
if exist "%TARGET%" (
    echo ERROR: %SystemRoot%\System32\%NAME%.scr could not be removed.
    echo        Was the request for administrator rights cancelled?
    goto :failed
)
echo Removed: %SystemRoot%\System32\%NAME%.scr

rem 3. Settings (per user)
if exist "%APPDATA%\%NAME%\" (
    set "ANSWER=N"
    set /p "ANSWER=Also delete the settings and the custom sources in %APPDATA%\%NAME%? [y/N] "
    call :settings
)
echo.
echo Done.
pause
exit /b 0

:settings
if /i not "%ANSWER%"=="Y" if /i not "%ANSWER%"=="J" (
    echo Settings kept.
    exit /b 0
)
rd /s /q "%APPDATA%\%NAME%" >nul 2>&1
if exist "%APPDATA%\%NAME%\" (
    echo ERROR: the settings folder could not be deleted completely.
) else (
    echo Settings deleted.
)
exit /b 0

:elevated
call :dodelete
if exist "%TARGET%" (
    echo ERROR: could not remove %TARGET%.
    pause
    exit /b 1
)
exit /b 0

:dodelete
del /f /q "%SYSDIR%\%NAME%.scr.*.old" >nul 2>&1
del /f /q "%TARGET%" >nul 2>&1
rem a running copy cannot be deleted - rename it, the .old file is removed next time
if exist "%TARGET%" move /y "%TARGET%" "%TARGET%.%RANDOM%.old" >nul 2>&1
exit /b 0

:failed
echo.
pause
exit /b 1
