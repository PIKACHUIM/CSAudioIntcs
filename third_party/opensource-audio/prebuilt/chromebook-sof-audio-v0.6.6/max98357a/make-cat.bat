@echo off
setlocal enabledelayedexpansion

rem Generates the driver catalog (.cat) for an INF package with Inf2Cat.
rem
rem   make-cat.bat [driver-directory]
rem
rem If no directory is passed, this script uses its own folder when it is a
rem ready package; otherwise it searches the usual WDK build output folders
rem next to the script (x64\Release\<name>, x64\Debug\<name>, out\package\<name>,
rem build\x64\Release\<name>).
rem
rem Reminder: sign the .sys (and any .dll/.exe that the INF lists) BEFORE
rem generating the catalog. Signing changes file hashes and makes an already
rem generated catalog stale. Sign the .cat after this script.

set "OSLIST=10_X64"
set "DRIVERDIR=%~1"
set "SCRIPTDIR=%~dp0"
if "%SCRIPTDIR:~-1%"=="\" set "SCRIPTDIR=%SCRIPTDIR:~0,-1%"

if defined DRIVERDIR goto :have_dir

set "STEM="
for %%F in ("%SCRIPTDIR%\*.inf") do if not defined STEM set "STEM=%%~nF"
if not defined STEM for %%F in ("%SCRIPTDIR%\*.inx") do if not defined STEM set "STEM=%%~nF"
if not defined STEM (
    echo no .inf or .inx found in %SCRIPTDIR%
    exit /b 1
)

call :try_dir "%SCRIPTDIR%"
if defined DRIVERDIR goto :have_dir
for %%C in (
    "%SCRIPTDIR%\x64\Release\%STEM%"
    "%SCRIPTDIR%\x64\Debug\%STEM%"
    "%SCRIPTDIR%\..\x64\Release\%STEM%"
    "%SCRIPTDIR%\..\x64\Debug\%STEM%"
    "%SCRIPTDIR%\..\..\x64\Release\%STEM%"
    "%SCRIPTDIR%\..\..\x64\Debug\%STEM%"
    "%SCRIPTDIR%\..\..\..\x64\Release\%STEM%"
    "%SCRIPTDIR%\..\..\..\x64\Debug\%STEM%"
    "%SCRIPTDIR%\..\out\package\%STEM%"
    "%SCRIPTDIR%\..\..\out\package\%STEM%"
    "%SCRIPTDIR%\..\..\..\out\package\%STEM%"
    "%SCRIPTDIR%\..\..\..\..\out\package\%STEM%"
    "%SCRIPTDIR%\..\build\x64\Release\%STEM%"
    "%SCRIPTDIR%\..\build\x64\Release"
    "%SCRIPTDIR%\..\..\build\x64\Release\%STEM%"
    "%SCRIPTDIR%\..\..\..\build\x64\Release\%STEM%"
    "%SCRIPTDIR%\..\release\%STEM%"
    "%SCRIPTDIR%\..\..\release\%STEM%"
) do (
    if not defined DRIVERDIR call :try_dir "%%~fC"
)
if not defined DRIVERDIR (
    echo Could not find a ready driver package for %STEM%.
    echo Build the driver first, or pass the package directory:
    echo     make-cat.bat ^<driver-directory^>
    exit /b 1
)

:have_dir
if "%DRIVERDIR:~-1%"=="\" set "DRIVERDIR=%DRIVERDIR:~0,-1%"
if not exist "%DRIVERDIR%" (
    echo driver directory not found: %DRIVERDIR%
    exit /b 1
)
dir /b "%DRIVERDIR%\*.inf" >nul 2>nul
if errorlevel 1 (
    echo no .inf in %DRIVERDIR%
    echo Note: .inx templates must be built with the WDK first; the build output contains the stamped .inf.
    exit /b 1
)

for %%F in ("%DRIVERDIR%\*.inf") do (
    findstr /r /i /c:"DriverVer *= *[0-9][0-9]/[0-9][0-9]/[0-9][0-9][0-9][0-9]" "%%~fF" >nul
    if errorlevel 1 (
        echo ERROR: %%~nxF has no stamped DriverVer.
        echo Build the driver package with the WDK first ^(stampinf fills in DriverVer^).
        exit /b 1
    )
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
echo NOTE: sign the .sys (and any .dll/.exe listed by the INF) first, then run this script, then sign the .cat.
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

:try_dir
set "CAND=%~1"
if not exist "%CAND%\%STEM%.inf" exit /b 0
if not exist "%CAND%\%STEM%.sys" exit /b 0
findstr /r /i /c:"DriverVer *= *[0-9][0-9]/[0-9][0-9]/[0-9][0-9][0-9][0-9]" "%CAND%\%STEM%.inf" >nul
if errorlevel 1 exit /b 0
set "DRIVERDIR=%CAND%"
exit /b 0
