@echo off
rem ---------------------------------------------------------------------------
rem  install-drivers.bat
rem  Installs the selected driver packages listed in ..\installer\payload.list
rem  via DPInst. Must run elevated; silent by design (called from Inno Setup
rem  or by hand from an admin console).
rem
rem  Arguments:
rem    1) selection bits (38 chars of 0/1, default all 1) in payload.list order:
rem         00 audio\csaudioamdsof      19 codec\rt5650
rem         01 audio\csaudiointcsof     20 codec\rt5514
rem         02 audio\csaudiosof4skl     21 codec\rt5663
rem         03 bus\acpbus               22 amp\max98357a
rem         04 bus\cbtable              23 amp\max98390
rem         05 bus\crosecbus            24 amp\opengmaxcodec
rem         06 bus\croseci2c            25 amp\rt1011
rem         07 bus\crosectypec          26 amp\rt1015
rem         08 bus\sklhdaudbus          27 amp\rt1019
rem         09 bus\intelpmc             28 audio\ssm4567
rem         10 bus\inteltcss            29 input\crostouchpad-synaptics
rem         11 bus\iaLPSS2_SPI          30 input\crostouchpad-cypress
rem         12 bus\iaLPSS2_UART2        31 input\crostouchpad-cypress-smbus
rem         13 codec\croseccodec        32 input\crostouchpad-atmel
rem         14 codec\cs42l42            33 input\crostouchpad-elan
rem         15 codec\da7219             34 input\crosfingerprint
rem         16 codec\nau8825            35 camera\ov5675
rem         17 codec\rt5682             36 camera\iaisp64_46xx_ADL
rem         18 codec\rt5682s            37 system\dptf_acpi
rem    2) CoolStar version                         new | legacy
rem       new    : synced CoolStar 1.0.6 / 1.0.5-1 set (max98390 1.0.2.0)
rem       legacy : pre-upgrade CoolStar set (max98390 1.0.1.0, sklhdaudbus
rem                1.0.5.0, csaudiosstavs 1.0.4.0, ...)
rem    3) channel mode                              normal | reverse
rem       reverse uses the self-signed UID-swap build: new -> max98390
rem       1.0.2.1, legacy -> max98390 1.0.1.1. Official 1.0.2.0/1.0.1.0
rem       have no reversed release.
rem    4) third-party open-source audio stack       none | cbsof | jinlon | intel
rem       The third-party audio stack replaces the CoolStar audio drivers
rem       (SOF sound card / MAX98390 are skipped when one is selected).
rem    5) clean install                             clean | noclean
rem       clean runs the bundled official CoolStar 1.0.5-1 installer first to
rem       reset the sound card / audio endpoints. It does not fix headphone
rem       auto-switching. A reboot is required afterwards.
rem
rem  Existing packages of every selected driver are uninstalled before the
rem  new package is installed, so upgrades/version switches/downgrades are not
rem  blocked by a newer DriverVer left in DriverStore.
rem
rem  The forced 4-channel TDM switches (sof_enable4ch.txt and
rem  TopologyOverride\speaker-tplg) are always removed: official CoolStar
rem  1.0.5-1 drives all four MAX98390 amplifiers through the default
rem  2-channel speaker mapping; forcing 4-channel TDM leaves them silent.
rem ---------------------------------------------------------------------------
setlocal enabledelayedexpansion
chcp 65001 >nul

set "ROOT=%~dp0.."
set "DPINST=%ROOT%\tools\dpinst\dpinst.exe"
set "LIST=%ROOT%\installer\payload.list"
set "DRV=%SystemRoot%\System32\Drivers"

set "SEL=%~1"
if not defined SEL set "SEL=11111111111111111111111111111111111111"
if "%SEL:~37,1%"=="" goto :bad_sel
if not "%SEL:~38,1%"=="" goto :bad_sel
echo(%SEL%| findstr /r "^[01]*$" >nul
if errorlevel 1 goto :bad_sel
set "BIT_SOF=%SEL:~1,1%"
set "BIT_AMP=%SEL:~23,1%"

set "VER=%~2"
if not defined VER set "VER=new"
if /i "%VER%"=="new" goto :ver_ok
if /i "%VER%"=="legacy" goto :ver_ok
echo [ERROR] unknown CoolStar version: "%VER%"
exit /b 1

:ver_ok
set "REV=%~3"
if not defined REV set "REV=normal"
if /i "%REV%"=="normal" goto :rev_ok
if /i "%REV%"=="reverse" goto :rev_ok
echo [ERROR] unknown channel mode: "%REV%"
exit /b 1

:rev_ok
set "OSS=%~4"
if not defined OSS set "OSS=none"
if /i "%OSS%"=="none" goto :oss_ok
if /i "%OSS%"=="cbsof" goto :oss_ok
if /i "%OSS%"=="jinlon" goto :oss_ok
if /i "%OSS%"=="intel" goto :oss_ok
echo [ERROR] unknown open-source audio stack: "%OSS%"
exit /b 1

:oss_ok
set "CLEAN=%~5"
if not defined CLEAN set "CLEAN=noclean"
if /i "%CLEAN%"=="clean" goto :clean_ok
if /i "%CLEAN%"=="noclean" goto :clean_ok
echo [ERROR] unknown clean-install mode: "%CLEAN%"
exit /b 1

:clean_ok
if not exist "%DPINST%" (
    echo [ERROR] dpinst.exe not found: "%DPINST%"
    exit /b 1
)
if not exist "%LIST%" (
    echo [ERROR] payload.list not found: "%LIST%"
    exit /b 1
)

echo === installing selected drivers (sel: %SEL%, version: %VER%, channels: %REV%, third-party: %OSS%, clean: %CLEAN%) ===

call :clear_4ch_switches

if /i "%CLEAN%"=="clean" call :run_official_clean

rem Detect currently installed drivers and uninstall them first, so the new
rem selection always installs cleanly (no stale/newer DriverStore packages).
if exist "%DRV%\csaudiointcsof.sys" echo [detect ] existing SOF sound card driver detected; uninstalling first
if exist "%DRV%\max98390.sys" echo [detect ] existing MAX98390 driver detected; uninstalling first
echo [cleanup ] uninstalling currently installed managed drivers before install...
call :remove_all_opensource
call :remove_all_coolstar

set /a FAILED=0

if /i "%OSS%"=="none" goto :stack_coolstar

echo [info   ] third-party audio stack "%OSS%" selected; CoolStar audio drivers are not installed
call :install_payload "oss"
call :install_oss
goto :install_done

:stack_coolstar
if "%BIT_SOF%"=="1" call :install_sof
if "%BIT_AMP%"=="1" call :install_amp
call :install_payload "%VER%"

:install_done
call :clear_4ch_switches

echo === install pass finished (failures: %FAILED%) ===
exit /b 0

:bad_sel
echo [ERROR] invalid selection string: "%SEL%" (expected 38 chars of 0/1)
exit /b 1

:run_official_clean
set "OFFICIAL=%ROOT%\tools\official\csaudiointcsof.1.0.5-1-installer.exe"
if not exist "%OFFICIAL%" (
    echo [warn   ] clean install skipped, official installer not found: "%OFFICIAL%"
    exit /b 0
)
echo [clean  ] running official CoolStar 1.0.5-1 installer to reset audio settings...
start "" /wait "%OFFICIAL%" /S
echo [clean  ] official installer finished: sound card reset, reboot required to take effect
ping -n 6 127.0.0.1 >nul
exit /b 0

:clear_4ch_switches
if exist "%DRV%\sof_enable4ch.txt" (
    del /f /q "%DRV%\sof_enable4ch.txt" >nul 2>nul
    echo [topo   ] removed forced 4ch switch
)
reg delete "HKLM\SOFTWARE\CoolStar\SOF\TopologyOverride" /v speaker-tplg /f >nul 2>nul
echo [topo   ] official default 2-channel speaker mapping
exit /b 0

:install_sof
echo [install] SOF sound card (csaudiointcsof 1.0.5.1)
call :copy_intcsof_files
call :install_one "audio\csaudiointcsof"
exit /b 0

:install_amp
if /i "%VER%"=="legacy" (
    if /i "%REV%"=="reverse" (
        call :install_one "amp\max98390-swap"
    ) else (
        call :install_one "legacy\amp\max98390"
    )
) else (
    if /i "%REV%"=="reverse" (
        call :install_one "amp\max98390-swap-1.0.2.1"
    ) else (
        call :install_one "amp\max98390"
    )
)
exit /b 0

:install_oss
if /i "%OSS%"=="cbsof" (
    call :install_one "opensource\chromebook-sof-audio\sklhdaudbus"
    call :install_one "opensource\chromebook-sof-audio\da7219"
    call :install_one "opensource\chromebook-sof-audio\max98357a"
    call :install_one "opensource\chromebook-sof-audio\cbsof"
)
if /i "%OSS%"=="jinlon" (
    call :install_one "opensource\jinlon-windows-audio\sklhdaudbus"
    call :install_one "opensource\jinlon-windows-audio\rt5682"
    call :install_one "opensource\jinlon-windows-audio\max98357a"
    call :install_one "opensource\jinlon-windows-audio\jinlonaudio"
    if exist "%ROOT%\scripts\setup-jinlon.ps1" powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\setup-jinlon.ps1"
)
if /i "%OSS%"=="intel" (
    call :install_one "opensource\intel-sof-windows\sofamp"
    call :install_one "opensource\intel-sof-windows\sofplay"
)
exit /b 0

:install_payload
set "MODE=%~1"
set /a N=0
for /f "usebackq eol=# delims=" %%D in ("%LIST%") do (
    set "ENTRY=%%D"
    call set "BIT=%%SEL:~!N!,1%%"
    set /a N+=1
    if "!BIT!"=="1" (
        set "REL=!ENTRY!"
        rem SOF sound card and MAX98390 are installed by their own code paths.
        if /i "!ENTRY!"=="audio\csaudiointcsof" set "REL="
        if /i "!ENTRY!"=="amp\max98390" set "REL="
        if defined REL (
            if /i "!MODE!"=="legacy" (
                if /i "!REL!"=="audio\csaudiosof4skl" set "REL=legacy\audio\csaudiosstavs"
                if /i "!REL!"=="amp\rt1015" set "REL=legacy\amp\rt1015"
                if /i "!REL!"=="audio\ssm4567" set "REL=legacy\audio\ssm4567"
                if /i "!REL!"=="bus\sklhdaudbus" set "REL=legacy\bus\sklhdaudbus"
                if /i "!REL!"=="codec\cs42l42" set "REL=legacy\codec\cs42l42"
                if /i "!REL!"=="codec\rt5682" set "REL=legacy\codec\rt5682"
                if /i "!REL!"=="codec\rt5682s" set "REL=legacy\codec\rt5682s"
                if /i "!REL!"=="codec\rt5514" set "REL="
                if /i "!REL!"=="codec\rt5650" set "REL="
                if /i "!REL!"=="codec\rt5663" set "REL="
            )
            if /i "!MODE!"=="oss" (
                if /i "!REL!"=="audio\csaudiosof4skl" set "REL="
                if /i "!REL!"=="bus\sklhdaudbus" set "REL="
                if /i "!REL!"=="amp\max98357a" set "REL="
                if /i "%OSS%"=="cbsof" if /i "!REL!"=="codec\da7219" set "REL="
                if /i "%OSS%"=="jinlon" if /i "!REL!"=="codec\rt5682" set "REL="
            )
        )
        if defined REL call :install_one "!REL!"
    )
)
exit /b 0


:remove_all_coolstar
rem Clean-install path: remove every CoolStar package variant first.
for /f "usebackq eol=# delims=" %%D in ("%LIST%") do call :remove_pkg "%%D"
call :remove_amp_variants
call :remove_pkg "legacy\amp\rt1015"
call :remove_pkg "legacy\audio\csaudiosstavs"
call :remove_pkg "legacy\audio\ssm4567"
call :remove_pkg "legacy\bus\sklhdaudbus"
call :remove_pkg "legacy\codec\cs42l42"
call :remove_pkg "legacy\codec\rt5682"
call :remove_pkg "legacy\codec\rt5682s"
call :remove_pkg "codec\nau88l25rvp"
exit /b 0


:remove_all_opensource
call :remove_pkg "opensource\chromebook-sof-audio\cbsof"
call :remove_pkg "opensource\chromebook-sof-audio\da7219"
call :remove_pkg "opensource\chromebook-sof-audio\max98357a"
call :remove_pkg "opensource\chromebook-sof-audio\sklhdaudbus"
call :remove_pkg "opensource\jinlon-windows-audio\jinlonaudio"
call :remove_pkg "opensource\jinlon-windows-audio\max98357a"
call :remove_pkg "opensource\jinlon-windows-audio\rt5682"
call :remove_pkg "opensource\jinlon-windows-audio\sklhdaudbus"
call :remove_pkg "opensource\intel-sof-windows\sofamp"
call :remove_pkg "opensource\intel-sof-windows\sofplay"
exit /b 0

:remove_amp_variants
call :remove_pkg "amp\max98390"
call :remove_pkg "amp\max98390-swap"
call :remove_pkg "amp\max98390-swap-1.0.2.1"
call :remove_pkg "legacy\amp\max98390"
exit /b 0


:remove_pkg
set "PKGREL=%~1"
if "%PKGREL%"=="" exit /b 0
set "PKGPATH=%PKGREL:/=\%"
if not exist "%ROOT%\drivers\%PKGPATH%\" exit /b 0
for %%I in ("%ROOT%\drivers\%PKGPATH%\*.inf") do (
    echo [remove ] %PKGREL%  %%~nxI
    "%DPINST%" /F /A /S /U "%%~fI" >nul 2>nul
)
exit /b 0

:install_one
set "REL=%~1"
if "%REL%"=="" exit /b 0
set "PATHREL=%REL:/=\%"
if not exist "%ROOT%\drivers\%PATHREL%\" (
    echo [skip   ] %REL%  ^(not present^)
    exit /b 0
)
echo [install] %REL%
if /i "%REL%"=="camera\iaisp64_46xx_ADL" goto :install_iaisp64
"%DPINST%" /F /A /SW /PATH "%ROOT%\drivers\%PATHREL%"
set "RC=!errorlevel!"
if not "!RC!"=="0" (
    echo [warn   ] %REL%  ^(dpinst exit !RC!^)
    set /a FAILED+=1
)
exit /b 0

:install_iaisp64
rem DPInst 2.1 is deprecated (removed from the WDK in Windows 10 1607) and
rem only stages this package: iaisp64.inf uses the modern version-decorated
rem models section "NTamd64.10.0...19041" plus a UMDF SecureCompanion
rem service, so DPInst leaves the IPU device without a bound driver (exit
rem 0x100). Use Windows' built-in pnputil so present devices are bound.
for %%I in ("%ROOT%\drivers\%PATHREL%\*.inf") do (
    pnputil /add-driver "%%~fI" /install
    set "RC=!errorlevel!"
    if "!RC!"=="0" (
        echo [bind   ] %REL%  bound to matching device
    ) else if "!RC!"=="259" (
        echo [stage  ] %REL%  staged; no matching device present
    ) else if "!RC!"=="3010" (
        echo [bind   ] %REL%  bound to matching device, reboot required
    ) else if "!RC!"=="1641" (
        echo [bind   ] %REL%  bound to matching device, reboot initiated
    ) else (
        echo [warn   ] %REL%  ^(pnputil exit !RC!^)
        set /a FAILED+=1
    )
)
exit /b 0

:copy_intcsof_files
rem csaudiointcsof.sys reads these files from System32\Drivers. They are not
rem in the INF CopyFiles list, so install them alongside the driver package.
set "SRC=%ROOT%\drivers\audio\csaudiointcsof"
set "DST=%DRV%"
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
echo [copy   ] csaudiointcsof extras to System32\Drivers
exit /b 0
