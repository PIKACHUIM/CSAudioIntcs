# Collects Redrix / CoolStar SOF audio routing data for channel-swap debugging.
#
#   powershell -ExecutionPolicy Bypass -File scripts\collect-redrix-audio.ps1
#
# Run as administrator for complete output (boot config, all registry exports
# and ACPI tables). Nothing is uploaded and nothing on the machine is changed.
#
# Writes to the desktop:
#   CSAudio-Redrix-Report-<yyyyMMdd-HHmmss>\report.txt
#   CSAudio-Redrix-Report-<yyyyMMdd-HHmmss>\acpi\*.bin
#   CSAudio-Redrix-Report-<yyyyMMdd-HHmmss>\reg\*.reg
#   CSAudio-Redrix-Report-<yyyyMMdd-HHmmss>.zip
#
# Options:
#   -OutputDirectory <path>   write the report somewhere other than the desktop

param(
    [string]$OutputDirectory
)

$ErrorActionPreference = 'SilentlyContinue'
$ProgressPreference = 'SilentlyContinue'

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$base = if ($OutputDirectory) { $OutputDirectory } else { [Environment]::GetFolderPath('Desktop') }
$dir = Join-Path $base ('CSAudio-Redrix-Report-' + $stamp)
$zip = $dir + '.zip'
$regDir = Join-Path $dir 'reg'
$acpiDir = Join-Path $dir 'acpi'
New-Item -ItemType Directory -Force -Path $dir, $regDir, $acpiDir | Out-Null

$lines = New-Object 'System.Collections.Generic.List[string]'
function W  { param([string]$Text = '') $script:lines.Add($Text) }
function Sec { param([string]$Text) W ''; W ('=== ' + $Text + ' ===') }

function Fmt-Value {
    param($Value)
    if ($null -eq $Value) { return '(null)' }
    if ($Value -is [byte[]]) {
        if ($Value.Length -eq 0) { return '(empty)' }
        $n = [Math]::Min($Value.Length, 128)
        $hex = @()
        for ($i = 0; $i -lt $n; $i++) { $hex += $Value[$i].ToString('X2') }
        $s = $hex -join ' '
        if ($Value.Length -gt $n) { $s += ' ... (' + $Value.Length + ' bytes)' }
        return $s
    }
    if ($Value -is [string[]]) { return ($Value -join '; ') }
    if ($Value -is [array]) { return (($Value | ForEach-Object { [string]$_ }) -join ', ') }
    return [string]$Value
}

function RegExport {
    param([string]$PSPath, [string]$FileName)
    if (-not (Test-Path -LiteralPath $PSPath)) { W ('  (missing) ' + $PSPath); return }
    $key = $PSPath -replace '^HKLM:\\', 'HKLM\' -replace '^HKCU:\\', 'HKCU\'
    $out = Join-Path $script:regDir $FileName
    & reg.exe export $key $out /y > $null 2>&1
    if (Test-Path -LiteralPath $out) {
        $len = (Get-Item -LiteralPath $out).Length
        W ('  exported ' + $FileName + ' (' + $len + ' bytes)')
    } else {
        W ('  export failed: ' + $key)
    }
}

function FileInfo {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path)) { W ('  (missing) ' + $Path); return }
    $f = Get-Item -LiteralPath $Path
    $hash = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLower()
    $vi = $f.VersionInfo
    $sig = Get-AuthenticodeSignature -LiteralPath $Path
    W ('  ' + $Path)
    W ('      size=' + $f.Length + '  sha256=' + $hash)
    W ('      filever=' + $vi.FileVersion + '  productver=' + $vi.ProductVersion + '  desc=' + $vi.FileDescription)
    W ('      signature=' + $sig.Status + '  signer=' + $(if ($sig.SignerCertificate) { $sig.SignerCertificate.Subject } else { '(none)' }))
}

function Dump-RegTree {
    param([string]$PSPath, [int]$Depth)
    if (-not (Test-Path -LiteralPath $PSPath)) { return }
    if ($Depth -gt 3) { return }
    $props = Get-ItemProperty -LiteralPath $PSPath
    if ($props) {
        foreach ($p in $props.PSObject.Properties) {
            if ($p.Name -like 'PS*') { continue }
            W (('  ' * $Depth) + $p.Name + ' = ' + (Fmt-Value $p.Value))
        }
    }
    foreach ($sub in @(Get-ChildItem -LiteralPath $PSPath)) {
        W (('  ' * $Depth) + '[' + $sub.PSChildName + ']')
        Dump-RegTree -PSPath $sub.PSPath -Depth ($Depth + 1)
    }
}

# ---------------------------------------------------------------- machine ---
W ('CSAudio Redrix audio report -- ' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'))
W ('computer: ' + $env:COMPUTERNAME + '   user: ' + $env:USERNAME)
W ('elevated: ' + ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator))

Sec 'Machine'
$cs = Get-CimInstance Win32_ComputerSystem
W ('  manufacturer : ' + $cs.Manufacturer)
W ('  model        : ' + $cs.Model)
W ('  system sku   : ' + $cs.SystemSKU)
$board = Get-CimInstance Win32_BaseBoard
W ('  baseboard    : ' + $board.Manufacturer + ' / ' + $board.Product)
$bios = Get-CimInstance Win32_BIOS
W ('  bios         : ' + $bios.SMBIOSBIOSVersion + ' (' + $bios.ReleaseDate + ')')
$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
W ('  cpu          : ' + $cpu.Name)
$os = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
W ('  windows      : ' + $os.ProductName + ' ' + $os.DisplayVersion + ' build ' + $os.CurrentBuild + '.' + $os.UBR)
$sb = try { (Confirm-SecureBootUEFI) } catch { 'unknown (' + $_.Exception.Message + ')' }
W ('  secure boot  : ' + $sb)

Sec 'BIOS registry (driver reads SystemProductName / SystemSKU from here)'
if (Test-Path 'HKLM:\HARDWARE\DESCRIPTION\System\BIOS') {
    $br = Get-ItemProperty 'HKLM:\HARDWARE\DESCRIPTION\System\BIOS'
    foreach ($p in $br.PSObject.Properties) {
        if ($p.Name -like 'PS*') { continue }
        W ('  ' + $p.Name + ' = ' + (Fmt-Value $p.Value))
    }
} else {
    W '  (missing)'
}

Sec 'Boot configuration (test signing)'
$bd = & bcdedit.exe /enum '{current}' 2>$null
if ($bd) {
    foreach ($line in $bd) {
        if ($line -match 'testsigning|nointegritychecks|integrityservices|hypervisorlaunchtype|bootmenupolicy') {
            W ('  ' + $line.Trim())
        }
    }
} else {
    W '  (bcdedit unavailable or not elevated)'
}

# ---------------------------------------------------------------- drivers ---
Sec 'Installed driver files (System32\drivers)'
$drvDir = Join-Path $env:SystemRoot 'System32\drivers'
$patterns = @('csaudiointcsof.sys', 'max98390.sys', 'sof-*.ri', 'intcsof3_vollim.bin', 'sof_signedlicense.bin',
              'dsm_param_*.bin', 'waves_params_*.bin', 'sof_enable4ch.txt')
$seen = @{}
foreach ($pat in $patterns) {
    foreach ($f in @(Get-ChildItem -LiteralPath $drvDir -Filter $pat)) {
        if ($seen.ContainsKey($f.FullName)) { continue }
        $seen[$f.FullName] = $true
        FileInfo -Path $f.FullName
    }
}
W ''
W ('  sof_enable4ch.txt present: ' + (Test-Path -LiteralPath (Join-Path $drvDir 'sof_enable4ch.txt')))
W ('  sof-adl-waves.ri present:  ' + (Test-Path -LiteralPath (Join-Path $drvDir 'sof-adl-waves.ri')))
W ('  sof-tgl-waves.ri present:  ' + (Test-Path -LiteralPath (Join-Path $drvDir 'sof-tgl-waves.ri')))

Sec 'Driver store copies'
$repo = Join-Path $env:SystemRoot 'System32\DriverStore\FileRepository'
foreach ($name in @('csaudiointcsof.inf_amd64_*', 'max98390.inf_amd64_*')) {
    foreach ($d in @(Get-ChildItem -LiteralPath $repo -Directory -Filter $name)) {
        W ('  ' + $d.FullName)
        foreach ($f in @(Get-ChildItem -LiteralPath $d.FullName -File | Sort-Object Name)) {
            $h = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash.ToLower()
            W ('      ' + $f.Name + '  ' + $f.Length + '  ' + $h)
        }
    }
}

Sec 'Driver packages (pnputil /enum-drivers, audio only)'
$pnputil = & pnputil.exe /enum-drivers 2>$null
$block = @()
$found = 0
foreach ($line in $pnputil) {
    if ($line -match '^\s*$') {
        if (($block -join ' ') -match 'csaudio|max98390|CoolStar|MX98390') {
            $block | ForEach-Object { W ('  ' + $_.Trim()) }
            W ''
            $found++
        }
        $block = @()
    } else {
        $block += $line
    }
}
if ($found -eq 0) { W '  (none)' }

# ---------------------------------------------------------------- devices ---
Sec 'Media devices'
$media = @(Get-PnpDevice -Class Media | Sort-Object Status, FriendlyName)
if ($media.Count -eq 0) { W '  (none)' }
foreach ($d in $media) {
    W ('  [' + $d.Status + '] ' + $d.FriendlyName + '   problem=' + $d.Problem)
    W ('      ' + $d.InstanceId)
}

Sec 'Audio endpoints'
$eps = @(Get-PnpDevice -Class AudioEndpoint | Sort-Object Status, FriendlyName)
if ($eps.Count -eq 0) { W '  (none)' }
foreach ($d in $eps) {
    W ('  [' + $d.Status + '] ' + $d.FriendlyName)
    W ('      ' + $d.InstanceId)
}

Sec 'ACPI amplifiers (ACPI\MX98390)'
$amps = @(Get-PnpDevice | Where-Object { $_.InstanceId -match '^ACPI\\MX98390' } | Sort-Object InstanceId)
W ('  count: ' + $amps.Count)
foreach ($d in $amps) {
    W ''
    W ('  [' + $d.Status + '] ' + $d.FriendlyName + '   problem=' + $d.Problem)
    W ('      instance: ' + $d.InstanceId)
    $suffix = ($d.InstanceId -split '\\')[-1]
    W ('      instance suffix (ACPI UID): ' + $suffix)
    $props = @(Get-PnpDeviceProperty -InstanceId $d.InstanceId | Sort-Object KeyName)
    foreach ($p in $props) {
        W ('      ' + $p.KeyName + ' [' + $p.Type + '] = ' + (Fmt-Value $p.Data))
    }
}

Sec 'Other audio ACPI nodes (RTL5682 / MAX98357 / MAX98360 / CSAUDIO)'
$others = @(Get-PnpDevice | Where-Object { $_.InstanceId -match '^ACPI\\(RTL5682|MX98357|MX98360|10508825)|^CSAUDIO\\' } | Sort-Object InstanceId)
if ($others.Count -eq 0) { W '  (none)' }
foreach ($d in $others) {
    W ('  [' + $d.Status + '] ' + $d.FriendlyName + '   problem=' + $d.Problem)
    W ('      ' + $d.InstanceId)
}

Sec 'Maxim amp registry (Enum\ACPI\MX98390)'
if (Test-Path 'HKLM:\SYSTEM\CurrentControlSet\Enum\ACPI\MX98390') {
    Dump-RegTree -PSPath 'HKLM:\SYSTEM\CurrentControlSet\Enum\ACPI\MX98390' -Depth 1
} else {
    W '  (missing)'
}

Sec 'Audio services'
foreach ($s in 'CsAudioIntcSOF', 'max98390', 'Audiosrv', 'AudioEndpointBuilder') {
    $svc = Get-Service $s
    if ($svc) {
        W ('  ' + $s + ' : ' + $svc.Status + ' / ' + $svc.StartType)
        $sp = 'HKLM:\SYSTEM\CurrentControlSet\Services\' + $s
        if (Test-Path $sp) {
            $vals = Get-ItemProperty $sp
            foreach ($p in $vals.PSObject.Properties) {
                if ($p.Name -like 'PS*' -or $p.Name -eq 'Security') { continue }
                W ('      ' + $p.Name + ' = ' + (Fmt-Value $p.Value))
            }
        }
    } else {
        W ('  ' + $s + ' : (not installed)')
    }
}

Sec 'Audio driver versions'
$drv = Get-CimInstance Win32_PnPSignedDriver |
    Where-Object { $_.DeviceClass -eq 'MEDIA' -or $_.DeviceName -match 'CoolStar|Maxim|98390|Realtek|Redrix' } |
    Sort-Object DeviceName
if (-not $drv) { W '  (none)' }
foreach ($d in $drv) {
    W ('  ' + $d.DeviceName)
    W ('      version ' + $d.DriverVersion + '  provider ' + $d.DriverProviderName + '  inf ' + $d.InfName + '  date ' + $d.DriverDate)
}

# ------------------------------------------------------------- endpoints ---
# Stored device format: 8-byte property header, then WAVEFORMATEX. For
# WAVEFORMATEXTENSIBLE the channel mask is at +28 (8 + 20).
Sec 'Render endpoints (MMDevices)'
foreach ($branch in @('Render', 'Capture')) {
    $root = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\' + $branch
    if (-not (Test-Path $root)) { continue }
    W ('  [' + $branch + ']')
    foreach ($key in @(Get-ChildItem $root)) {
        $props = Get-ItemProperty (Join-Path $key.PSPath 'Properties')
        $name = $props.'{a45c254e-df1c-4efd-8020-67d146a850e0},2'
        $desc = $props.'{b3f8fa53-0004-438e-9003-51a46e139bfc},6'
        $fmt = $props.'{f19f064d-082c-4e27-bc73-6882a1bb8e4c},0'
        $state = (Get-ItemProperty $key.PSPath).DeviceState
        $tag = '?'; $ch = '?'; $rate = '?'; $bits = '?'; $mask = '?'
        if ($fmt -is [byte[]] -and $fmt.Length -ge 16) {
            $tag = '0x{0:X4}' -f [BitConverter]::ToUInt16($fmt, 8)
            $ch = [BitConverter]::ToUInt16($fmt, 10)
            $rate = [BitConverter]::ToUInt32($fmt, 12)
            $bits = [BitConverter]::ToUInt16($fmt, 8 + 14)
            if ($fmt.Length -ge 32) { $mask = '0x{0:X8}' -f [BitConverter]::ToUInt32($fmt, 8 + 20) }
        }
        W ('    ' + $name + '   [state=' + $state + ' tag=' + $tag + ' channels=' + $ch + ' rate=' + $rate + ' bits=' + $bits + ' mask=' + $mask + ']')
        if ($desc) { W ('        desc: ' + $desc) }
        W ('        key: ' + $key.PSChildName)
    }
}

# ---------------------------------------------------------- registry dumps --
Sec 'Registry exports'
RegExport 'HKLM:\SOFTWARE\CoolStar' 'CoolStar-SOF.reg'
RegExport 'HKLM:\SYSTEM\CurrentControlSet\Enum\ACPI\MX98390' 'Enum-ACPI-MX98390.reg'
RegExport 'HKLM:\SYSTEM\CurrentControlSet\Enum\ACPI\RTL5682' 'Enum-ACPI-RTL5682.reg'
RegExport 'HKLM:\SYSTEM\CurrentControlSet\Enum\CSAUDIO' 'Enum-CSAUDIO.reg'
RegExport 'HKLM:\SYSTEM\CurrentControlSet\Control\Class\{4d36e96c-e325-11ce-bfc1-08002be10318}' 'Class-Media.reg'
RegExport 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Render' 'MMDevices-Render.reg'
RegExport 'HKLM:\HARDWARE\DESCRIPTION\System\BIOS' 'Hardware-BIOS.reg'
RegExport 'HKLM:\SYSTEM\CurrentControlSet\Services\CsAudioIntcSOF' 'Service-CsAudioIntcSOF.reg'
RegExport 'HKLM:\SYSTEM\CurrentControlSet\Services\max98390' 'Service-max98390.reg'

# ------------------------------------------------------------- ACPI tables --
Sec 'ACPI tables'
$acpiType = @'
using System;
using System.Runtime.InteropServices;
public static class AcpiDump {
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern uint EnumSystemFirmwareTables(uint provider, IntPtr buffer, uint size);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern uint GetSystemFirmwareTable(uint provider, uint tableId, byte[] buffer, uint size);
}
'@
try {
    Add-Type -TypeDefinition $acpiType -ErrorAction Stop
    $provider = [uint32]0x41435049   # 'ACPI'
    $count = [AcpiDump]::EnumSystemFirmwareTables($provider, [IntPtr]::Zero, 0)
    $ids = @()
    if ($count -gt 0) {
        $buf = [Runtime.InteropServices.Marshal]::AllocHGlobal([int]$count)
        try {
            $got = [AcpiDump]::EnumSystemFirmwareTables($provider, $buf, $count)
            for ($i = 0; $i -lt ($got / 4); $i++) {
                $ids += [Runtime.InteropServices.Marshal]::ReadInt32($buf, $i * 4)
            }
        } finally {
            [Runtime.InteropServices.Marshal]::FreeHGlobal($buf)
        }
    }
    if ($ids.Count -eq 0) { $ids = @(0) }
    # EnumSystemFirmwareTables does not list the DSDT; ask for it explicitly.
    if (-not ($ids -contains 0x54445344)) { $ids += 0x54445344 }
    $seenSig = @{}
    $n = 0
    foreach ($id in $ids) {
        $size = [AcpiDump]::GetSystemFirmwareTable($provider, [uint32]$id, $null, 0)
        if ($size -eq 0) { continue }
        $data = New-Object byte[] $size
        $got = [AcpiDump]::GetSystemFirmwareTable($provider, [uint32]$id, $data, $size)
        if ($got -eq 0) { continue }
        $sig = ''
        if ($data.Length -ge 4) {
            $sig = [Text.Encoding]::ASCII.GetString($data, 0, 4) -replace '[^A-Za-z0-9_]', '_'
        } else {
            $sig = 'UNKN'
        }
        $idx = 0
        if ($seenSig.ContainsKey($sig)) { $idx = $seenSig[$sig] + 1 } else { $idx = 1 }
        $seenSig[$sig] = $idx
        $file = Join-Path $acpiDir ($sig + '_' + $idx + '.bin')
        [IO.File]::WriteAllBytes($file, $data)
        W ('  ' + $sig + '_' + $idx + '.bin  (' + $data.Length + ' bytes)')
        $n++
    }
    W ('  tables dumped: ' + $n)
} catch {
    W ('  ACPI table dump failed: ' + $_.Exception.Message)
}

# ----------------------------------------------------------------- report ---
$report = Join-Path $dir 'report.txt'
$lines -join "`r`n" | Set-Content -LiteralPath $report -Encoding UTF8
Compress-Archive -Path (Join-Path $dir '*') -DestinationPath $zip -Force

Write-Host ''
Write-Host ('report folder: ' + $dir)
Write-Host ('report zip   : ' + $zip)
Write-Host 'Send the zip back.'
