# Toggle the DSP speaker EQ without rebooting: 6-set-eq.ps1 -Off  /  6-set-eq.ps1 -On
# Stops the Windows audio service briefly so the DSP device can be restarted. Silent.
param([switch]$Off, [switch]$On)
$ErrorActionPreference = 'Continue'
$dsp = Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -like 'CSAUDIO\ADSP*' } | Select-Object -First 1
$dp = "HKLM:\SYSTEM\CurrentControlSet\Enum\$($dsp.InstanceId)\Device Parameters"
$val = 0; if ($Off) { $val = 1 }
Set-ItemProperty -Path $dp -Name SpeakerEqOff -Value $val -Type DWord
Write-Host "SpeakerEqOff = $val"
Stop-Service Audiosrv -Force
Start-Sleep -Seconds 1
& pnputil.exe /restart-device "$($dsp.InstanceId)"
Start-Sleep -Seconds 3
Start-Service Audiosrv
Start-Sleep -Seconds 2
$r = Get-ItemProperty -Path $dp
'Device: {0} | SpeakerEqActive={1} | StartStatus=0x{2:X8} | TplgSent={3}' -f (Get-PnpDevice -InstanceId $dsp.InstanceId).Status, $r.SpeakerEqActive, [uint32]$r.StartStatus, $r.SpkTplgSent
