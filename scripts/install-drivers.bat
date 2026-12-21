@echo off
rem ---------------------------------------------------------------------------
rem  install-drivers.bat
rem  Installs every driver folder listed in ..\installer\payload.list via DPInst.
rem  Must run elevated. Silent by design (called from the Inno Setup installer
rem  or by hand from an admin console).
rem
rem  Optional arguments:
rem    1) codec driver instead of codec\nau8825
rem         nau8825      (default, CoolStar)
rem         nau88l25rvp  (Nuvoton reference driver; same ACPI\10508825)
rem    2) max98390 driver instead of amp\max98390
rem         max98390       (default, official WHQL 1.0.2.0)
rem         max98390-swap  (Redrix four-speaker channel-swap build 1.0.1.1)
rem ---------------------------------------------------------------------------
setlocal enabledelayedexpansion
chcp 65001 >nul

set "ROOT=%~dp0.."
set "DPINST=%ROOT%\tools\dpinst\dpinst.exe"
set "LIST=%ROOT%\installer\payload.list"

set "CODEC=%~1"
if not defined CODEC set "CODEC=nau8825"
if /i "%CODEC%"=="nau8825" goto :codec_ok
if /i "%CODEC%"=="nau88l25rvp" goto :codec_ok
echo [ERROR] unknown codec driver: "%CODEC%"
exit /b 1

:codec_ok
set "AMP=%~2"
if not defined AMP set "AMP=max98390"
if /i "%AMP%"=="max98390" goto :amp_ok
if /i "%AMP%"=="max98390-swap" goto :amp_ok
echo [ERROR] unknown max98390 driver: "%AMP%"
exit /b 1

:amp_ok
if not exist "%DPINST%" (
    echo [ERROR] dpinst.exe not found: "%DPINST%"
    exit /b 1
)
if not exist "%LIST%" (
    echo [ERROR] payload.list not found: "%LIST%"
    exit /b 1
)

echo === installing driver payload (codec: %CODEC%, max98390: %AMP%) ===

set /a FAILED=0
for /f "usebackq eol=# delims=" %%D in ("%LIST%") do (
    set "REL=%%D"
    if /i "!REL!"=="codec\nau8825" set "REL=codec\!CODEC!"
    if /i "!REL!"=="amp\max98390" set "REL=amp\!AMP!"
    call :install_one "!REL!"
)

echo === install pass finished (failures: %FAILED%) ===
exit /b 0

:install_one
set "REL=%~1"
if "%REL%"=="" exit /b 0
set "PATHREL=%REL:/=\%"
if not exist "%ROOT%\drivers\%PATHREL%\" (
    echo [skip   ] %REL%  ^(not present^)
    exit /b 0
)
if /i "%REL%"=="audio\csaudiointcsof" call :copy_intcsof_files
echo [install] %REL%
"%DPINST%" /F /A /SW /PATH "%ROOT%\drivers\%PATHREL%"
set "RC=!errorlevel!"
if not "!RC!"=="0" (
    echo [warn   ] %REL%  ^(dpinst exit !RC!^)
    set /a FAILED+=1
)
exit /b 0

:copy_intcsof_files
rem csaudiointcsof.sys reads these files from System32\Drivers. They are not
rem in the INF CopyFiles list, so install them alongside the driver package.
rem sof_enable4ch.txt switches the speaker pipeline to 4 TDM slots (quad
rem endpoint); without it only the first two MAX98390 amps get audio and the
rem woofer pair stays silent on boards like Redrix.
set "SRC=%ROOT%\drivers\audio\csaudiointcsof"
set "DST=%SystemRoot%\System32\Drivers"
if exist "%SRC%\intcsof3_vollim.bin" (
    copy /y "%SRC%\intcsof3_vollim.bin" "%DST%\intcsof3_vollim.bin" >nul
    if errorlevel 1 echo [warn   ] could not copy intcsof3_vollim.bin
)
if exist "%SRC%\sof_signedlicense.bin" (
    if exist "%DST%\sof_signedlicense.bin" (
        fc /b "%DST%\sof_signedlicense.bin" "%SRC%\sof_signedlicense.bin" >nul 2>nul
        if errorlevel 1 (
            if not exist "%DST%\sof_signedlicense.bin.bak" (
                copy /y "%DST%\sof_signedlicense.bin" "%DST%\sof_signedlicense.bin.bak" >nul
            )
        )
    )
    copy /y "%SRC%\sof_signedlicense.bin" "%DST%\sof_signedlicense.bin" >nul
    if errorlevel 1 echo [warn   ] could not copy sof_signedlicense.bin
)
if exist "%SRC%\sof_enable4ch.txt" (
    copy /y "%SRC%\sof_enable4ch.txt" "%DST%\sof_enable4ch.txt" >nul
    if errorlevel 1 echo [warn   ] could not copy sof_enable4ch.txt
)
rem Boards with four MAX98390 amplifiers need the 4-channel speaker topology.
rem csaudiointcsof.sys reads speaker-tplg from
rem HKLM\SOFTWARE\CoolStar\SOF\TopologyOverride at load time; only a value
rem containing "max98390" enables the 4-slot TDM path (together with
rem sof_enable4ch.txt). Count the present PnP amps instead of matching a
rem specific SMBIOS product name so other 4x MAX98390 boards work too.
set "AMPCOUNT=0"
for /f "usebackq delims=" %%N in (`powershell -NoProfile -ExecutionPolicy Bypass -Command "$n = @(Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object { $_.InstanceId -like 'ACPI\MX98390\*' }).Count; if ($null -eq $n) { 0 } else { $n }" 2^>nul`) do set "AMPCOUNT=%%N"
if !AMPCOUNT! GEQ 4 (
    reg add "HKLM\SOFTWARE\CoolStar\SOF\TopologyOverride" /v speaker-tplg /t REG_SZ /d max98390 /f >nul
    if errorlevel 1 (
        echo [warn   ] could not set speaker-tplg=max98390
    ) else (
        echo [reg    ] !AMPCOUNT!x MX98390 detected, speaker-tplg=max98390
    )
) else if !AMPCOUNT! GTR 0 (
    echo [skip   ] !AMPCOUNT!x MX98390 detected, keeping 2-channel topology
)
echo [copy   ] csaudiointcsof extras to System32\Drivers
exit /b 0
