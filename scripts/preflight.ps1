# Verifies that the payload referenced by installer\payload.list is complete
# before Inno Setup packages it. Fails the build on anything missing.

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$list = Join-Path $root 'installer\payload.list'
$dp   = Join-Path $root 'tools\dpinst\dpinst.exe'

if (-not (Test-Path $list)) { throw "payload.list not found: $list" }

$errors = New-Object System.Collections.Generic.List[string]
$warns  = New-Object System.Collections.Generic.List[string]
$count  = 0

foreach ($line in Get-Content -LiteralPath $list) {
    $entry = $line.Trim()
    if ($entry -eq '' -or $entry.StartsWith('#')) { continue }

    $dir = Join-Path $root ('drivers\' + $entry)
    if (-not (Test-Path -LiteralPath $dir)) {
        $errors.Add("missing folder: drivers\$entry")
        continue
    }

    $infs = @(Get-ChildItem -LiteralPath $dir -Filter '*.inf' -File)
    if ($infs.Count -eq 0) { $errors.Add("no .inf in drivers\$entry") }

    $sys = @(Get-ChildItem -LiteralPath $dir -Filter '*.sys' -File)
    $cat = @(Get-ChildItem -LiteralPath $dir -Filter '*.cat' -File)
    if ($sys.Count -eq 0) { $warns.Add("no .sys in drivers\$entry (placeholder only?)") }
    if ($cat.Count -eq 0) { $warns.Add("no .cat in drivers\$entry (unsigned package)") }

    foreach ($i in $infs) {
        $ref = Select-String -LiteralPath $i.FullName -Pattern '^\s*CatalogFile\s*=' -ErrorAction SilentlyContinue
        if ($ref) {
            $catName = ($ref.Line -split '=', 2)[1].Trim()
            if (-not (Test-Path -LiteralPath (Join-Path $dir $catName))) {
                $errors.Add("$entry\$($i.Name) references $catName but it is missing")
            }
        }
    }

    $count++
}

if (-not (Test-Path -LiteralPath $dp)) { $errors.Add('tools\dpinst\dpinst.exe is missing') }

# Pre-upgrade CoolStar packages shipped under drivers\legacy for the installer's
# legacy / old-max98390 options. They are not in payload.list, so check them here.
$legacy = @(
    'legacy\amp\max98390',
    'legacy\amp\rt1015',
    'legacy\audio\csaudiosstavs',
    'legacy\audio\ssm4567',
    'legacy\bus\sklhdaudbus',
    'legacy\codec\cs42l42',
    'legacy\codec\rt5682',
    'legacy\codec\rt5682s'
)
foreach ($entry in $legacy) {
    $dir = Join-Path $root ('drivers\' + $entry)
    if (-not (Test-Path -LiteralPath $dir)) {
        $errors.Add("missing folder: drivers\$entry")
        continue
    }
    $infs = @(Get-ChildItem -LiteralPath $dir -Filter '*.inf' -File)
    if ($infs.Count -eq 0) { $errors.Add("no .inf in drivers\$entry") }
    $sys = @(Get-ChildItem -LiteralPath $dir -Filter '*.sys' -File)
    $cat = @(Get-ChildItem -LiteralPath $dir -Filter '*.cat' -File)
    if ($sys.Count -eq 0) { $warns.Add("no .sys in drivers\$entry (placeholder only?)") }
    if ($cat.Count -eq 0) { $warns.Add("no .cat in drivers\$entry (unsigned package)") }
    foreach ($i in $infs) {
        $ref = Select-String -LiteralPath $i.FullName -Pattern '^\s*CatalogFile\s*=' -ErrorAction SilentlyContinue
        if ($ref) {
            $catName = ($ref.Line -split '=', 2)[1].Trim()
            if (-not (Test-Path -LiteralPath (Join-Path $dir $catName))) {
                $errors.Add("$entry\$($i.Name) references $catName but it is missing")
            }
        }
    }
}

# Optional max98390 channel-reversal packages used by the installer's
# "reverse L/R channels" option. They are not in payload.list.
$optional = @(
    'amp\max98390-swap',
    'amp\max98390-swap-1.0.2.1'
)
foreach ($entry in $optional) {
    $dir = Join-Path $root ('drivers\' + $entry)
    if (-not (Test-Path -LiteralPath $dir)) {
        $errors.Add("missing folder: drivers\$entry")
        continue
    }
    $infs = @(Get-ChildItem -LiteralPath $dir -Filter '*.inf' -File)
    if ($infs.Count -eq 0) { $errors.Add("no .inf in drivers\$entry") }
    $sys = @(Get-ChildItem -LiteralPath $dir -Filter '*.sys' -File)
    $cat = @(Get-ChildItem -LiteralPath $dir -Filter '*.cat' -File)
    if ($sys.Count -eq 0) { $warns.Add("no .sys in drivers\$entry (placeholder only?)") }
    if ($cat.Count -eq 0) { $warns.Add("no .cat in drivers\$entry (unsigned package)") }
    foreach ($i in $infs) {
        $ref = Select-String -LiteralPath $i.FullName -Pattern '^\s*CatalogFile\s*=' -ErrorAction SilentlyContinue
        if ($ref) {
            $catName = ($ref.Line -split '=', 2)[1].Trim()
            if (-not (Test-Path -LiteralPath (Join-Path $dir $catName))) {
                $errors.Add("$entry\$($i.Name) references $catName but it is missing")
            }
        }
    }
}

# Optional open-source audio stacks installed by the installer's open-source
# component. They are not in payload.list, so check them here.
$opensource = @(
    'opensource\chromebook-sof-audio\cbsof',
    'opensource\chromebook-sof-audio\da7219',
    'opensource\chromebook-sof-audio\max98357a',
    'opensource\chromebook-sof-audio\sklhdaudbus',
    'opensource\jinlon-windows-audio\jinlonaudio',
    'opensource\jinlon-windows-audio\max98357a',
    'opensource\jinlon-windows-audio\rt5682',
    'opensource\jinlon-windows-audio\sklhdaudbus',
    'opensource\intel-sof-windows\sofamp',
    'opensource\intel-sof-windows\sofplay'
)
foreach ($entry in $opensource) {
    $dir = Join-Path $root ('drivers\' + $entry)
    if (-not (Test-Path -LiteralPath $dir)) {
        $errors.Add("missing folder: drivers\$entry")
        continue
    }
    $infs = @(Get-ChildItem -LiteralPath $dir -Filter '*.inf' -File)
    if ($infs.Count -eq 0) { $errors.Add("no .inf in drivers\$entry") }
    $sys = @(Get-ChildItem -LiteralPath $dir -Filter '*.sys' -File)
    $cat = @(Get-ChildItem -LiteralPath $dir -Filter '*.cat' -File)
    if ($sys.Count -eq 0) { $warns.Add("no .sys in drivers\$entry (placeholder only?)") }
    if ($cat.Count -eq 0) { $warns.Add("no .cat in drivers\$entry (unsigned package)") }
    foreach ($i in $infs) {
        $ref = Select-String -LiteralPath $i.FullName -Pattern '^\s*CatalogFile\s*=' -ErrorAction SilentlyContinue
        if ($ref) {
            $catName = ($ref.Line -split '=', 2)[1].Trim()
            if (-not (Test-Path -LiteralPath (Join-Path $dir $catName))) {
                $errors.Add("$entry\$($i.Name) references $catName but it is missing")
            }
        }
    }
}

$ca = Join-Path $root 'certs\pikachu-certificate-install.exe'
if (-not (Test-Path -LiteralPath $ca)) {
    $errors.Add('certs\pikachu-certificate-install.exe is missing (the catalogs cannot be trusted without it)')
}

# Official CoolStar 1.0.5-1 installer payload used by the optional clean install.
$official = Join-Path $root 'tools\official\csaudiointcsof.1.0.5-1-installer.exe'
if (-not (Test-Path -LiteralPath $official)) {
    $errors.Add('tools\official\csaudiointcsof.1.0.5-1-installer.exe is missing')
} else {
    $officialHash = (Get-FileHash -LiteralPath $official -Algorithm SHA256).Hash.ToLower()
    $expectedOfficialHash = 'a147b28f6535e58724e4ef5a602e4ac214c5babb097a80941816b888ddee0e1e'
    if ($officialHash -ne $expectedOfficialHash) {
        $errors.Add("tools\official\csaudiointcsof.1.0.5-1-installer.exe hash mismatch: $officialHash")
    }
}

Write-Host ("payload entries : {0}" -f $count)
Write-Host ("dpinst.exe      : {0}" -f (Test-Path -LiteralPath $dp))
Write-Host ("ca installer    : {0}" -f (Test-Path -LiteralPath $ca))
Write-Host ("official 1051   : {0}" -f (Test-Path -LiteralPath $official))

foreach ($w in $warns)  { Write-Host ("WARN  " + $w) -ForegroundColor Yellow }
foreach ($e in $errors) { Write-Host ("ERROR " + $e) -ForegroundColor Red }

if ($errors.Count -gt 0) { throw ("preflight failed with {0} error(s)" -f $errors.Count) }
Write-Host 'preflight OK' -ForegroundColor Green
