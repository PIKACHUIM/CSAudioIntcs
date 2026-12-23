# Removes all Jinlon audio drivers, test certificate, and disables test-signing.
# Run from an elevated PowerShell, then reboot.
$ErrorActionPreference = 'Continue'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path

if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw 'Please run this script as Administrator.'
}

$names = 'jinlonaudio.inf', 'rt5682.inf', 'max98357a.inf', 'sklhdaudbus.inf', 'jinlonsof.inf'
$cur = $null
foreach ($line in (& pnputil.exe /enum-drivers)) {
    if ($line -match '^\s*Published Name\s*:\s*(oem\d+\.inf)') { $cur = $Matches[1] }
    elseif ($line -match '^\s*Original Name\s*:\s*(\S+)' -and $cur) {
        if ($names -contains $Matches[1].ToLower()) {
            Write-Host "Removing $($Matches[1]) ($cur)"
            & pnputil.exe /delete-driver $cur /uninstall /force
        }
        $cur = $null
    }
}

$cer = Join-Path $here 'jinlon-test.cer'
if (Test-Path $cer) {
    $thumb = (New-Object Security.Cryptography.X509Certificates.X509Certificate2 $cer).Thumbprint
    foreach ($store in 'Root', 'TrustedPublisher') {
        Get-ChildItem "Cert:\LocalMachine\$store" | Where-Object Thumbprint -eq $thumb | Remove-Item
    }
}

& bcdedit.exe /set '{current}' testsigning off
Write-Host 'Done. Reboot to finish.'
