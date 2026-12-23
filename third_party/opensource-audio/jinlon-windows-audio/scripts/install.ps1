# Jinlon Windows Audio Driver Installer
# Run from an elevated PowerShell. Silent (plays no test sounds).
$ErrorActionPreference = 'Continue'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path

if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw 'Please run this script as Administrator.'
}

Write-Host '== 1. Checking Secure Boot & test-signing status'
try {
    if (Confirm-SecureBootUEFI) {
        throw 'Secure Boot is enabled in UEFI. Disable Secure Boot first, then re-run this script (required for test-signed drivers).'
    }
} catch [System.PlatformNotSupportedException] {
    # Legacy BIOS / unsupported query, continue
}

$bcd = (& bcdedit.exe /enum '{current}' 2>&1) -join "`n"
$testSigningWasOn = $bcd -match '(?i)testsigning\s+Yes'
Write-Host ("   testsigning currently active: {0}" -f $testSigningWasOn)

Write-Host '== 2. Creating System Restore point'
try {
    Enable-ComputerRestore -Drive "$env:SystemDrive\" -ErrorAction SilentlyContinue
    Checkpoint-Computer -Description 'Before Jinlon Windows Audio Driver' -RestorePointType MODIFY_SETTINGS -ErrorAction Stop
    Write-Host '   Created.'
} catch {
    Write-Warning "   Skipped restore point: $($_.Exception.Message)"
}

Write-Host '== 3. Importing test certificate (LocalMachine Root + TrustedPublisher)'
$cer = Join-Path $here 'jinlon-test.cer'
if (-not (Test-Path $cer)) { throw "Certificate not found: $cer" }
Import-Certificate -FilePath $cer -CertStoreLocation Cert:\LocalMachine\Root | Out-Null
Import-Certificate -FilePath $cer -CertStoreLocation Cert:\LocalMachine\TrustedPublisher | Out-Null

if (-not $testSigningWasOn) {
    Write-Host '== 4. Enabling Windows test-signing mode'
    & bcdedit.exe /set '{current}' testsigning on
    if ($LASTEXITCODE -ne 0) { throw 'bcdedit failed (make sure Secure Boot is disabled in UEFI).' }
}

Write-Host '== 5. Installing driver packages (sklhdaudbus, max98357a, rt5682, jinlonaudio)'
$rebootNeeded = -not $testSigningWasOn
foreach ($p in 'sklhdaudbus\sklhdaudbus.inf', 'max98357a\max98357a.inf', 'rt5682\rt5682.inf', 'jinlonaudio\jinlonaudio.inf') {
    $full = Join-Path (Join-Path $here 'drivers') $p
    if (-not (Test-Path $full)) { $full = Join-Path $here $p }
    if (-not (Test-Path $full)) { throw "Driver INF not found: $p (extract the full ZIP before running install.cmd)" }
    Write-Host "   Installing $p ..."
    & pnputil.exe /add-driver $full /install
    Write-Host "   -> exit $LASTEXITCODE"
    if ($LASTEXITCODE -eq 3010) { $rebootNeeded = $true }
}

# Unlock HKLM:\SOFTWARE\JinlonAudio for standard users and auto-detect Hatch board from SMBIOS
try {
    $jp = 'HKLM:\SOFTWARE\JinlonAudio'
    if (-not (Test-Path $jp)) { New-Item -Path $jp -Force | Out-Null }
    $acl = Get-Acl $jp
    $rule = New-Object System.Security.AccessControl.RegistryAccessRule('BUILTIN\Users','SetValue,CreateSubKey,ReadKey','ContainerInherit,ObjectInherit','None','Allow')
    $acl.SetAccessRule($rule)
    Set-Acl $jp $acl

    $smbios = ((Get-CimInstance Win32_ComputerSystemProduct -ErrorAction SilentlyContinue).Name + ' ' +
               (Get-CimInstance Win32_BaseBoard -ErrorAction SilentlyContinue).Product).ToLowerInvariant()
    $boardMap = [ordered]@{ jinlon = 0; akemi = 1; dragonair = 2; dratini = 3; kindred = 4; kled = 5 }
    $detected = 0; $detectedName = 'jinlon (default)'
    foreach ($k in $boardMap.Keys) {
        if ($smbios -match $k) { $detected = $boardMap[$k]; $detectedName = $k; break }
    }
    Set-ItemProperty -Path $jp -Name 'BoardId' -Value ([uint32]$detected) -Type DWord
    Write-Host "   Speaker board profile: $detectedName (BoardId=$detected)"
} catch {}

Write-Host ''
if (-not $testSigningWasOn) {
    Write-Host 'Test-signing was just enabled. REBOOT now so Windows loads the drivers.'
    Write-Host 'If any audio device does not start after reboot, run this script one more time.'
} elseif ($rebootNeeded) {
    Write-Host 'Done. Please REBOOT your Chromebook to complete installation.'
} else {
    Write-Host 'Done. Drivers are active (no reboot needed).'
}
