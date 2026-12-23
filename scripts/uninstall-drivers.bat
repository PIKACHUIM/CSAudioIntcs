@echo off
rem ---------------------------------------------------------------------------
rem  uninstall-drivers.bat
rem  Removes every driver package listed in ..\installer\payload.list.
rem  Runs from the Inno Setup uninstaller or by hand from an admin console.
rem ---------------------------------------------------------------------------
setlocal
chcp 65001 >nul

set "ROOT=%~dp0.."
set "DPINST=%ROOT%\tools\dpinst\dpinst.exe"
set "LIST=%ROOT%\installer\payload.list"

if not exist "%DPINST%" (
    echo [ERROR] dpinst.exe not found: "%DPINST%"
    exit /b 1
)

echo === removing driver payload ===

for /f "usebackq eol=# delims=" %%D in ("%LIST%") do (
    call :remove_one "%%D"
)

rem The installer may have installed the alternate Nuvoton codec package instead
rem of the default one (both bind ACPI\10508825). Remove it if present.
call :remove_one "codec\nau88l25rvp"

rem The installer may have installed the alternate max98390 packages instead
rem of the official one (both bind ACPI\MX98390). Remove them if present.
call :remove_one "amp\max98390-swap"
call :remove_one "amp\max98390-swap-1.0.2.1"

rem The installer may have installed the pre-upgrade CoolStar packages instead
rem of the current ones (each legacy folder binds the same hardware as its
rem current counterpart). Remove them if present.
call :remove_one "legacy\amp\max98390"
call :remove_one "legacy\amp\rt1015"
call :remove_one "legacy\audio\csaudiosstavs"
call :remove_one "legacy\audio\ssm4567"
call :remove_one "legacy\bus\sklhdaudbus"
call :remove_one "legacy\codec\cs42l42"
call :remove_one "legacy\codec\rt5682"
call :remove_one "legacy\codec\rt5682s"

rem Optional open-source audio stacks (Chromebook SOF Audio, Jinlon, Intel SOF).
call :remove_one "opensource\chromebook-sof-audio\cbsof"
call :remove_one "opensource\chromebook-sof-audio\da7219"
call :remove_one "opensource\chromebook-sof-audio\max98357a"
call :remove_one "opensource\chromebook-sof-audio\sklhdaudbus"
call :remove_one "opensource\jinlon-windows-audio\jinlonaudio"
call :remove_one "opensource\jinlon-windows-audio\max98357a"
call :remove_one "opensource\jinlon-windows-audio\rt5682"
call :remove_one "opensource\jinlon-windows-audio\sklhdaudbus"
call :remove_one "opensource\intel-sof-windows\sofamp"
call :remove_one "opensource\intel-sof-windows\sofplay"

rem Jinlon audio stack registry settings (BoardId/ACL created by installer).
reg delete "HKLM\SOFTWARE\JinlonAudio" /f >nul 2>nul
if exist "%SystemRoot%\System32\Drivers\cbsof" rd /s /q "%SystemRoot%\System32\Drivers\cbsof" >nul 2>nul
if exist "%SystemRoot%\System32\Drivers\jinlonsof" rd /s /q "%SystemRoot%\System32\Drivers\jinlonsof" >nul 2>nul

rem Remove the forced 4-channel speaker switch/override, otherwise a later
rem reinstall would keep the 4-channel endpoint instead of the official
rem 1.0.5-1 default 2-channel mapping.
if exist "%SystemRoot%\System32\Drivers\sof_enable4ch.txt" (
    echo [remove ] sof_enable4ch.txt
    del /f /q "%SystemRoot%\System32\Drivers\sof_enable4ch.txt" >nul 2>nul
)
rem Remove the speaker topology override written by earlier builds.
reg delete "HKLM\SOFTWARE\CoolStar\SOF\TopologyOverride" /v speaker-tplg /f >nul 2>nul

rem The bundled CA installer registers its own uninstaller. Drivers are already
rem gone at this point, so removing the trust is the last step.
if exist "%ProgramFiles(x86)%\Pikacu Test CA Truster\unins000.exe" (
    echo [remove ] signing roots
    "%ProgramFiles(x86)%\Pikacu Test CA Truster\unins000.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
) else if exist "%ProgramFiles%\Pikacu Test CA Truster\unins000.exe" (
    echo [remove ] signing roots
    "%ProgramFiles%\Pikacu Test CA Truster\unins000.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
)

echo === uninstall pass finished ===
exit /b 0

:remove_one
set "REL=%~1"
if "%REL%"=="" exit /b 0
set "PATHREL=%REL:/=\%"
if not exist "%ROOT%\drivers\%PATHREL%\" exit /b 0

for %%I in ("%ROOT%\drivers\%PATHREL%\*.inf") do (
    echo [remove ] %REL%  %%~nxI
    "%DPINST%" /F /A /S /U "%%~fI"
)
exit /b 0
