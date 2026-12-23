# Remove non-present (ghost) Jinlon AudioEndpoint devices left over from earlier driver versions.
# Run from an elevated PowerShell.
$ghosts = Get-PnpDevice -Class AudioEndpoint | Where-Object {
    $_.FriendlyName -like '*Jinlon*' -and $_.Status -ne 'OK'
}
Write-Host ("Found {0} non-present Jinlon AudioEndpoint devices." -f ($ghosts | Measure-Object).Count)
$removed = 0
foreach ($d in $ghosts) {
    $out = pnputil /remove-device "$($d.InstanceId)" 2>&1
    if ($LASTEXITCODE -eq 0) {
        $removed++
    } else {
        Write-Host ("   skip {0}: {1}" -f $d.InstanceId, ($out -join ' '))
    }
}
Write-Host ("Removed {0} ghost endpoints." -f $removed)
