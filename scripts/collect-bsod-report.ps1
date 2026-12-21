# Collects everything needed to diagnose a csaudiointcsof bluescreen.
#
#   powershell -ExecutionPolicy Bypass -File scripts\collect-bsod-report.ps1
#
# Run as administrator (needed to read C:\Windows\Minidump and C:\Windows\MEMORY.DMP).
#
# Writes a folder + zip on the desktop:
#   CSAudio-BSOD-Report-<yyyyMMdd-HHmmss>\report.txt
#   CSAudio-BSOD-Report-<yyyyMMdd-HHmmss>\dumps\...
#   CSAudio-BSOD-Report-<yyyyMMdd-HHmmss>.zip
#
# Nothing is uploaded and no boot or driver setting is changed. The only files
# written are inside the report folder on the desktop (plus the zip).
#
# Options:
#   -IncludeMemoryDump   also copy C:\Windows\MEMORY.DMP (can be 1-2 GB)
#   -KeepFolder          do not delete the folder after zipping

param(
    [switch]$IncludeMemoryDump,
    [switch]$KeepFolder
)

$ErrorActionPreference = 'SilentlyContinue'
$ProgressPreference = 'SilentlyContinue'

$lines = New-Object 'System.Collections.Generic.List[string]'
function W  { param([string]$Text = '') $script:lines.Add($Text) }
function Sec { param([string]$Text) W ''; W ('=== ' + $Text + ' ===') }
function Is-Admin {
    try {
        return ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    } catch { return $false }
}
function Sha256 {
    param([string]$Path)
    try { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() } catch { return '<unreadable>' }
}
function Describe-File {
    param([string]$Label, [string]$Path)
    if (Test-Path -LiteralPath $Path) {
        $f = Get-Item -LiteralPath $Path
        W ('  ' + $Label + ' : PRESENT')
        W ('      path : ' + $Path)
        W ('      size : ' + $f.Length + '   modified : ' + $f.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))
        W ('      sha256 : ' + (Sha256 $Path))
        if ($f.Extension -ieq '.sys' -or $f.Extension -ieq '.cat') {
            $sig = Get-AuthenticodeSignature -LiteralPath $Path
            W ('      signature : ' + $sig.Status)
            if ($sig.SignerCertificate) { W ('      signer    : ' + $sig.SignerCertificate.Subject) }
        }
    } else {
        W ('  ' + $Label + ' : MISSING  (' + $Path + ')')
    }
}

$desktop = [Environment]::GetFolderPath('Desktop')
$stamp   = Get-Date -Format 'yyyyMMdd-HHmmss'
$outDir  = Join-Path $desktop ('CSAudio-BSOD-Report-' + $stamp)
$dumpDir = Join-Path $outDir 'dumps'
New-Item -ItemType Directory -Path $outDir  -Force | Out-Null
New-Item -ItemType Directory -Path $dumpDir -Force | Out-Null

# ---------------------------------------------------------------- header ----
W ('ChromeBook BSOD / csaudiointcsof report -- ' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'))
W ('computer: ' + $env:COMPUTERNAME + '   user: ' + $env:USERNAME)
W ('elevated: ' + (Is-Admin))

# --------------------------------------------------------------- machine ----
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

# ------------------------------------------------------------ testsigning ---
Sec 'Boot configuration (test signing)'
$bcd = & bcdedit.exe /enum '{current}' 2>$null
foreach ($l in $bcd) { W ('  ' + $l) }
$ts = 'unknown'
foreach ($l in $bcd) {
    if ($l -match 'testsigning\s+(\S+)') { $ts = $Matches[1] }
}
W ('  testsigning parsed : ' + $ts)
if ($ts -ne 'Yes') {
    W '  NOTE: test signing is not active. An unsigned/modified driver will be refused with Code 52.'
}

# ----------------------------------------------------------- driver files ---
Sec 'Driver files in System32\Drivers'
$sysRoot = $env:SystemRoot
Describe-File 'csaudiointcsof.sys'    (Join-Path $sysRoot 'System32\Drivers\csaudiointcsof.sys')
Describe-File 'sof_signedlicense.bin' (Join-Path $sysRoot 'System32\Drivers\sof_signedlicense.bin')
Describe-File 'intcsof3_vollim.bin'   (Join-Path $sysRoot 'System32\Drivers\intcsof3_vollim.bin')

Sec 'Driver package files (DriverStore)'
$repo = Join-Path $sysRoot 'System32\DriverStore\FileRepository'
$pkgs = @(Get-ChildItem -LiteralPath $repo -Directory -Filter 'csaudiointcsof*' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)
if ($pkgs.Count -eq 0) { W '  (no csaudiointcsof* folder in DriverStore)' }
foreach ($p in $pkgs) {
    W ('  ' + $p.FullName + '   (' + $p.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss') + ')')
    foreach ($f in @(Get-ChildItem -LiteralPath $p.FullName -File -ErrorAction SilentlyContinue)) {
        $extra = ''
        if ($f.Extension -ieq '.sys') {
            $sig = Get-AuthenticodeSignature -LiteralPath $f.FullName
            $extra = '  sig=' + $sig.Status
        }
        W ('      ' + $f.Name + '  ' + $f.Length + '  sha256=' + (Sha256 $f.FullName) + $extra)
    }
}

Sec 'pnputil /enum-drivers (audio related)'
$pnputil = & pnputil.exe /enum-drivers 2>$null
$block = @()
$found = 0
foreach ($line in $pnputil) {
    if ($line -match '^\s*$') {
        if (($block -join ' ') -match 'csaudiointcsof|max98390|max98357|sklhdaudbus') {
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

# --------------------------------------------------------------- devices ----
Sec 'Media / audio devices'
$devs = @(Get-PnpDevice -ErrorAction SilentlyContinue | Where-Object {
    $_.Class -eq 'MEDIA' -or $_.Class -eq 'AudioEndpoint' -or $_.InstanceId -match '^CSAUDIO\\' -or $_.InstanceId -match '^ACPI\\(MX98390|MX98357A|MX98360)'
} | Sort-Object Class, Status, FriendlyName)
if ($devs.Count -eq 0) { W '  (none)' }
foreach ($d in $devs) {
    W ('  [' + $d.Status + '] ' + $d.Class + ' / ' + $d.FriendlyName)
    W ('      ' + $d.InstanceId + '   problem=' + $d.Problem)
    if ($d.Problem -ne 0 -and $d.Problem -ne $null) {
        $code = [int]$d.Problem
        W ('      problem code ' + $code + ' (0x' + $code.ToString('X') + ')')
    }
}

Sec 'Audio services'
foreach ($s in 'CsAudioIntcSOF', 'Audiosrv', 'AudioEndpointBuilder') {
    $svc = Get-Service $s
    if ($svc) {
        W ('  ' + $s + ' : ' + $svc.Status + ' / ' + $svc.StartType)
    } else {
        W ('  ' + $s + ' : not found')
    }
}

# ------------------------------------------------------------- registry -----
Sec 'Service registry (CsAudioIntcSOF)'
$svcKey = 'HKLM:\SYSTEM\CurrentControlSet\Services\CsAudioIntcSOF'
if (Test-Path $svcKey) {
    $props = Get-ItemProperty $svcKey
    foreach ($n in 'ImagePath', 'Start', 'Type', 'ErrorControl', 'DisplayName') {
        W ('  ' + $n + ' = ' + $props.$n)
    }
    $param = Join-Path $svcKey 'Parameters'
    if (Test-Path $param) {
        foreach ($pr in (Get-ItemProperty $param).PSObject.Properties) {
            if ($pr.Name -notmatch '^PS') { W ('  Parameters\' + $pr.Name + ' = ' + $pr.Value) }
        }
    }
} else {
    W '  (service key missing)'
}
$coolKey = 'HKLM:\SOFTWARE\CoolStar\SOF'
if (Test-Path $coolKey) {
    W ''
    W 'CoolStar\SOF registry:'
    foreach ($pr in (Get-ItemProperty $coolKey).PSObject.Properties) {
        if ($pr.Name -notmatch '^PS') { W ('  ' + $pr.Name + ' = ' + $pr.Value) }
    }
    & reg.exe export 'HKLM\SOFTWARE\CoolStar\SOF' (Join-Path $outDir 'coolstar-sof.reg') /y > $null 2>&1
} else {
    W '  HKLM\SOFTWARE\CoolStar\SOF : not present'
}
if (Test-Path $svcKey) {
    & reg.exe export 'HKLM\SYSTEM\CurrentControlSet\Services\CsAudioIntcSOF' (Join-Path $outDir 'service-csaudiointcsof.reg') /y > $null 2>&1
}

# ------------------------------------------------------------ bugcheck ------
Sec 'BugCheck events (System log, Event ID 1001)'
$bc = @(Get-WinEvent -FilterHashtable @{ LogName = 'System'; Id = 1001 } -MaxEvents 10 -ErrorAction SilentlyContinue)
if ($bc.Count -eq 0) { W '  (none)' }
foreach ($e in $bc) {
    W ('  ' + $e.TimeCreated.ToString('yyyy-MM-dd HH:mm:ss') + '  [' + $e.ProviderName + ']')
    $msg = ($e.Message -replace "`r?`n", ' | ')
    W ('      ' + $msg)
}

Sec 'Kernel-Power 41 / unexpected shutdown events'
$kp = @(Get-WinEvent -FilterHashtable @{ LogName = 'System'; Id = 41 } -MaxEvents 5 -ErrorAction SilentlyContinue)
if ($kp.Count -eq 0) { W '  (no Kernel-Power 41)' }
foreach ($e in $kp) {
    W ('  ' + $e.TimeCreated.ToString('yyyy-MM-dd HH:mm:ss') + '  ' + (($e.Message -replace "`r?`n", ' | ')))
}

# ---------------------------------------------------------------- dumps -----
Sec 'Crash dump files'
$cc = 'HKLM:\SYSTEM\CurrentControlSet\Control\CrashControl'
$ccp = Get-ItemProperty $cc
W ('  CrashDumpEnabled = ' + $ccp.CrashDumpEnabled + '  (0=none 1=complete 2=kernel 3=small 7=automatic)')
W ('  DumpFile         = ' + $ccp.DumpFile)
W ('  MinidumpDir      = ' + $ccp.MinidumpDir)
W ('  AlwaysKeepMemoryDump = ' + $ccp.AlwaysKeepMemoryDump)

$dumpsCopied = 0
$minis = @(Get-ChildItem -LiteralPath (Join-Path $sysRoot 'Minidump') -Filter '*.dmp' -File -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)
if ($minis.Count -eq 0) {
    W '  minidumps: (none in C:\Windows\Minidump)'
} else {
    W ('  minidumps: ' + $minis.Count)
    $n = 0
    foreach ($m in $minis) {
        $n++
        $c = 'not copied'
        if ($n -le 10) {
            try {
                Copy-Item -LiteralPath $m.FullName -Destination (Join-Path $dumpDir $m.Name) -Force -ErrorAction Stop
                $c = 'copied'
                $dumpsCopied++
            } catch { $c = 'copy failed: ' + $_.Exception.Message }
        }
        W ('      ' + $m.Name + '  ' + $m.Length + ' bytes  ' + $m.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss') + '  ' + $c)
    }
}

$memDump = Join-Path $sysRoot 'MEMORY.DMP'
if (Test-Path -LiteralPath $memDump) {
    $md = Get-Item -LiteralPath $memDump
    W ('  MEMORY.DMP: ' + $md.Length + ' bytes  ' + $md.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))
    $wantMem = $IncludeMemoryDump -or ($dumpsCopied -eq 0 -and $md.Length -le 1610612736)
    if ($wantMem) {
        try {
            Copy-Item -LiteralPath $memDump -Destination (Join-Path $dumpDir 'MEMORY.DMP') -Force -ErrorAction Stop
            W '      copied into the report'
            $dumpsCopied++
        } catch {
            W ('      copy failed: ' + $_.Exception.Message)
        }
    } else {
        W '      not copied (too large for the zip or minidumps already present; re-run with -IncludeMemoryDump)'
    }
} else {
    W '  MEMORY.DMP: (none)'
}
if ($dumpsCopied -eq 0) {
    W '  WARNING: no dump was found. To capture a dump for the next crash run as admin:'
    W '      wmic recoveros set DebugInfoType = 3'
    W '    (or set HKLM\SYSTEM\CurrentControlSet\Control\CrashControl CrashDumpEnabled = 3)'
    W '    and make sure the system drive has a page file.'
}

# --------------------------------------------------------------- WER --------
Sec 'WER reports mentioning csaudiointcsof'
$werRoot = Join-Path $env:ProgramData 'Microsoft\Windows\WER\ReportArchive'
$werHit = 0
$werDirs = @(Get-ChildItem -LiteralPath $werRoot -Directory -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 40)
$werOut = Join-Path $outDir 'wer'
foreach ($d in $werDirs) {
    $werFile = Join-Path $d.FullName 'Report.wer'
    if (-not (Test-Path -LiteralPath $werFile)) { continue }
    $hit = Select-String -LiteralPath $werFile -Pattern 'csaudiointcsof' -SimpleMatch -Quiet -ErrorAction SilentlyContinue
    if ($hit) {
        $werHit++
        W ('  ' + $d.Name + '   ' + $d.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))
        New-Item -ItemType Directory -Path $werOut -Force | Out-Null
        Copy-Item -LiteralPath $werFile -Destination (Join-Path $werOut ($d.Name + '-Report.wer')) -Force -ErrorAction SilentlyContinue
    }
}
if ($werHit -eq 0) { W '  (none)' }

# -------------------------------------------------------- setupapi log ------
Sec 'setupapi.dev.log tail (last 1200 lines)'
$setupLog = Join-Path $sysRoot 'INF\setupapi.dev.log'
if (Test-Path -LiteralPath $setupLog) {
    $tail = @(Get-Content -LiteralPath $setupLog -Tail 1200 -ErrorAction SilentlyContinue)
    $tail | Set-Content -LiteralPath (Join-Path $outDir 'setupapi.dev.tail.txt') -Encoding UTF8
    W ('  copied ' + $tail.Count + ' lines to setupapi.dev.tail.txt')
} else {
    W '  (setupapi.dev.log missing)'
}

# ---------------------------------------------------------------- write -----
$reportPath = Join-Path $outDir 'report.txt'
$lines -join "`r`n" | Set-Content -LiteralPath $reportPath -Encoding UTF8

$zipPath = $outDir + '.zip'
Remove-Item -LiteralPath $zipPath -Force -ErrorAction SilentlyContinue
try {
    Compress-Archive -Path (Join-Path $outDir '*') -DestinationPath $zipPath -Force -ErrorAction Stop
} catch {
    Write-Host ('zip failed: ' + $_.Exception.Message) -ForegroundColor Yellow
}

Write-Host ''
Write-Host ('report folder : ' + $outDir)
if (Test-Path -LiteralPath $zipPath) { Write-Host ('report zip    : ' + $zipPath) }
Write-Host ('dumps copied  : ' + $dumpsCopied)
if ($bc.Count -gt 0) {
    Write-Host ('last bugcheck : ' + (($bc[0].Message -replace "`r?`n", ' ')))
}
if (-not (Is-Admin)) {
    Write-Host 'NOTE: run from an elevated PowerShell so minidumps and MEMORY.DMP can be copied.' -ForegroundColor Yellow
}
Write-Host 'Attach the zip file to the issue.'
if ($KeepFolder -eq $false -and (Test-Path -LiteralPath $zipPath)) {
    # keep the folder; it is small and lets the user inspect report.txt
}
