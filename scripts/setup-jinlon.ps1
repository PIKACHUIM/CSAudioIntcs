# Configures HKLM\SOFTWARE\JinlonAudio BoardId for the Jinlon Windows Audio stack.
# Matches upstream scripts/install.ps1: unlock the key for standard users and pick
# the speaker profile from SMBIOS model / board product.
$ErrorActionPreference = 'SilentlyContinue'

$jp = 'HKLM:\SOFTWARE\JinlonAudio'
if (-not (Test-Path -LiteralPath $jp)) {
    New-Item -Path $jp -Force | Out-Null
}

try {
    $acl = Get-Acl -Path $jp
    $rule = New-Object System.Security.AccessControl.RegistryAccessRule(
        'BUILTIN\Users', 'SetValue,CreateSubKey,ReadKey',
        'ContainerInherit,ObjectInherit', 'None', 'Allow')
    $acl.SetAccessRule($rule)
    Set-Acl -Path $jp -AclObject $acl
} catch { }

$smbios = ((Get-CimInstance Win32_ComputerSystemProduct -ErrorAction SilentlyContinue).Name + ' ' +
           (Get-CimInstance Win32_BaseBoard -ErrorAction SilentlyContinue).Product).ToLowerInvariant()
$boardMap = [ordered]@{ jinlon = 0; akemi = 1; dragonair = 2; dratini = 3; kindred = 4; kled = 5 }
$detected = 0
$detectedName = 'jinlon (default)'
foreach ($k in $boardMap.Keys) {
    if ($smbios -match $k) {
        $detected = $boardMap[$k]
        $detectedName = $k
        break
    }
}
Set-ItemProperty -LiteralPath $jp -Name 'BoardId' -Value ([uint32]$detected) -Type DWord
Write-Host ('JinlonAudio BoardId set to ' + $detected + ' (' + $detectedName + ')')
exit 0
