@echo off
setlocal enabledelayedexpansion

rem Generates the driver catalog (.cat) for an INF package with Inf2Cat.
rem
rem   make-cat.bat [driver-directory]
rem
rem Uses the script folder when it contains an .inf, otherwise the current
rem directory. Inf2Cat.exe is located automatically: PATH first, then the
rem newest Windows Kits/SDK under Program Files.
rem
rem Reminder: sign the .sys BEFORE generating the catalog. Signing a .sys
rem changes its hash, which would make an already generated catalog stale.

set "OSLIST=Vista_X86,Vista_X64,7_X86,7_X64,8_X86,8_X64,6_3_X86,6_3_X64,10_X86,10_X64"

set "DRIVERDIR=%~1"
set "SCRIPTDIR=%~dp0"
if not defined DRIVERDIR (
    if exist "%SCRIPTDIR%*.inf" (
        set "DRIVERDIR=%SCRIPTDIR%"
    ) else (
        set "DRIVERDIR=%CD%"
    )
)
if "%DRIVERDIR:~-1%"=="\" set "DRIVERDIR=%DRIVERDIR:~0,-1%"

if not exist "%DRIVERDIR%" (
    echo driver directory not found: %DRIVERDIR%
    exit /b 1
)
dir /b "%DRIVERDIR%\*.inf" >nul 2>nul
if errorlevel 1 (
    echo no .inf in %DRIVERDIR%
    exit /b 1
)

set "INF2CAT="
for /f "delims=" %%I in ('where Inf2Cat.exe 2^>nul') do (
    if not defined INF2CAT set "INF2CAT=%%~fI"
)

if not defined INF2CAT (
    set "KITS_A=%ProgramFiles(x86)%\Windows Kits"
    set "KITS_B=%ProgramFiles%\Windows Kits"
    for %%K in ("!KITS_A!" "!KITS_B!") do (
        if exist "%%~K" (
            for /d %%M in ("%%~K\*") do (
                if exist "%%~M\bin" (
                    for /f "delims=" %%V in ('dir /b /ad /o-n "%%~M\bin" 2^>nul') do (
                        if not defined INF2CAT if exist "%%~M\bin\%%V\x86\Inf2Cat.exe" set "INF2CAT=%%~M\bin\%%V\x86\Inf2Cat.exe"
                        if not defined INF2CAT if exist "%%~M\bin\%%V\x64\Inf2Cat.exe" set "INF2CAT=%%~M\bin\%%V\x64\Inf2Cat.exe"
                    )
                )
            )
        )
    )
)

if not defined INF2CAT (
    echo Inf2Cat.exe not found.
    echo Install the Windows SDK or add its bin^<version^>\x86 folder to PATH and retry.
    exit /b 1
)

echo driver dir : %DRIVERDIR%
echo inf2cat    : %INF2CAT%
for %%F in ("%DRIVERDIR%\*.inf") do echo inf file(s): %%~nxF
echo.
echo NOTE: sign the .sys first, then run this script, then sign the .cat.
echo.

set "LOG=%TEMP%\inf2cat_%RANDOM%%RANDOM%.log"
"%INF2CAT%" /v /os:%OSLIST% /driver:"%DRIVERDIR%" > "%LOG%" 2>&1
set "RC=%ERRORLEVEL%"
type "%LOG%"

findstr /i /c:"Signability test failed" "%LOG%" >nul 2>nul
if not errorlevel 1 set "RC=1"
del "%LOG%" >nul 2>nul

echo.
if not "%RC%"=="0" (
    echo Inf2Cat failed ^(exit %RC%^).
    exit /b 1
)

set "FOUNDCAT="
for %%F in ("%DRIVERDIR%\*.cat") do (
    set "FOUNDCAT=1"
    echo catalog    : %%~fF  ^(%%~zF bytes^)
    for /f "delims=" %%H in ('certutil -hashfile "%%~fF" SHA256 2^>nul ^| findstr /r /c:"^[0-9a-fA-F][0-9a-fA-F ]*$"') do echo   sha256: %%H
)
if not defined FOUNDCAT echo no .cat generated.
echo Inf2Cat OK.
exit /b 0
