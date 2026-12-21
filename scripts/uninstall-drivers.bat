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

rem The installer may have installed the alternate max98390 package instead
rem of the official one (both bind ACPI\MX98390). Remove it if present.
call :remove_one "amp\max98390-swap"

rem Remove the 4-channel speaker switch copied for csaudiointcsof, otherwise a
rem later reinstall of an older package would keep the 4-channel endpoint.
if exist "%SystemRoot%\System32\Drivers\sof_enable4ch.txt" (
    echo [remove ] sof_enable4ch.txt
    del /f /q "%SystemRoot%\System32\Drivers\sof_enable4ch.txt" >nul 2>nul
)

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
