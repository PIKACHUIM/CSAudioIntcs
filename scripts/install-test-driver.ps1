# Installs the unsigned test build of csaudiointcsof on a machine that has
# test signing turned on. Must run elevated.
#
#   powershell -ExecutionPolicy Bypass -File install-test-driver.ps1
#
# It does three things only:
#   1. checks that test signing is active (otherwise stops and tells you how)
#   2. copies intcsof3_vollim.bin, sof_enable4ch.txt and the test
#      sof_signedlicense.bin next to the installed driver (an existing
#      sof_signedlicense.bin is backed up once to sof_signedlicense.bin.bak)
#   3. runs pnputil /add-driver drivers\csaudiointcsof.inf /install
#
# It does not touch certificates, the boot configuration, or any trust store.

$ErrorActionPreference = 'Stop'

$here    = Split-Path -Parent $MyInvocation.MyCommand.Path
$drivers = Join-Path $here 'drivers'
if (-not (Test-Path -LiteralPath $drivers)) {
    $drivers = Join-Path $here '..\drivers\audio\csaudiointcsof'
}
$sys     = Join-Path $drivers 'csaudiointcsof.sys'
$inf     = Join-Path $drivers 'csaudiointcsof.inf'
$vollim  = Join-Path $drivers 'intcsof3_vollim.bin'
$license = Join-Path $drivers 'sof_signedlicense.bin'
$enable4ch = Join-Path $drivers 'sof_enable4ch.txt'

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    Write-Host 'ERROR: right-click PowerShell -> Run as administrator, then run this script again.' -ForegroundColor Red
    exit 1
}

foreach ($f in @($sys, $inf, $vollim, $license)) {
    if (-not (Test-Path -LiteralPath $f)) {
        Write-Host ('ERROR: missing file: ' + $f) -ForegroundColor Red
        exit 1
    }
}

Write-Host ''
Write-Host 'driver to install:'
Write-Host ('  ' + $sys)
Write-Host ('  sha256 ' + (Get-FileHash -LiteralPath $sys -Algorithm SHA256).Hash.ToLowerInvariant())
Write-Host ('  ' + $inf)
Write-Host ('  ' + $vollim)
Write-Host ('  ' + $license)
Write-Host ('  sha256 ' + (Get-FileHash -LiteralPath $license -Algorithm SHA256).Hash.ToLowerInvariant())
if (Test-Path -LiteralPath $enable4ch) { Write-Host ('  ' + $enable4ch) }

# --- 1) test signing -------------------------------------------------------
$bcd = & bcdedit.exe /enum '{current}' 2>$null
$testSigning = $false
foreach ($line in $bcd) {
    if ($line -match 'testsigning\s+Yes') { $testSigning = $true }
}
if (-not $testSigning) {
    Write-Host ''
    Write-Host 'ERROR: test signing is not turned on (bcdedit shows no "testsigning Yes").' -ForegroundColor Red
    Write-Host 'Run as administrator, then reboot before trying again:'
    Write-Host '    bcdedit /set testsigning on'
    Write-Host ''
    Write-Host 'Note: test signing requires Secure Boot to be off. Check with: Confirm-SecureBootUEFI'
    exit 1
}
$sb = try { (Confirm-SecureBootUEFI) } catch { $false }
if ($sb -eq $true) {
    Write-Host 'WARNING: Secure Boot reports enabled; test signing normally cannot work with Secure Boot on.' -ForegroundColor Yellow
}

$sig = Get-AuthenticodeSignature -LiteralPath $sys
Write-Host ('signature state of test sys: ' + $sig.Status + ' (expected: modified/unsigned, accepted only because test signing is on)')

# --- 2) intcsof3_vollim.bin + test license ---------------------------------
$dstDir     = Join-Path $env:SystemRoot 'System32\Drivers'
$dstVollim  = Join-Path $dstDir 'intcsof3_vollim.bin'
$dstLicense = Join-Path $dstDir 'sof_signedlicense.bin'

Copy-Item -LiteralPath $vollim -Destination $dstVollim -Force
Write-Host ('copied ' + $dstVollim)

if (Test-Path -LiteralPath $dstLicense) {
    $existingHash = (Get-FileHash -LiteralPath $dstLicense -Algorithm SHA256).Hash.ToLowerInvariant()
    $newHash      = (Get-FileHash -LiteralPath $license  -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($existingHash -ne $newHash) {
        $bak = $dstLicense + '.bak'
        if (-not (Test-Path -LiteralPath $bak)) {
            Copy-Item -LiteralPath $dstLicense -Destination $bak -Force
            Write-Host ('existing sof_signedlicense.bin backed up to ' + $bak)
        }
    }
}
Copy-Item -LiteralPath $license -Destination $dstLicense -Force
Write-Host ('copied ' + $dstLicense)

$dstEnable4ch = Join-Path $dstDir 'sof_enable4ch.txt'
if (Test-Path -LiteralPath $enable4ch) {
    Copy-Item -LiteralPath $enable4ch -Destination $dstEnable4ch -Force
    Write-Host ('copied ' + $dstEnable4ch + ' (4-channel speaker pipeline)')
} else {
    Write-Host ('WARNING: ' + $enable4ch + ' not found; the speaker endpoint will stay 2-channel') -ForegroundColor Yellow
}

# --- 3) install the driver package -----------------------------------------
Write-Host ''
Write-Host '=== pnputil /add-driver csaudiointcsof.inf /install ==='
& pnputil.exe /add-driver $inf /install
$rc = $LASTEXITCODE
Write-Host ('pnputil exit code: ' + $rc)

if ($rc -ne 0) {
    Write-Host ''
    Write-Host 'pnputil failed. Common causes:' -ForegroundColor Yellow
    Write-Host '  - test signing not active after reboot (run: bcdedit /enum "{current}")'
    Write-Host '  - driver package locked (close apps using audio, or reboot)'
    Write-Host '  - an older CoolStar package is still bound (check with pnputil /enum-drivers)'
    exit $rc
}

Write-Host ''
Write-Host 'done. Next:'
Write-Host '  - Device Manager -> Sound, video and game controllers -> CoolStar SOF Audio (WDM)'
Write-Host '  - try playing a sound'
Write-Host '  - if Windows bluescreens, reboot and run collect-bsod-report.ps1 as administrator'
Write-Host '    and send the C:\Users\<you>\Desktop\CSAudio-BSOD-Report-*.zip file'
