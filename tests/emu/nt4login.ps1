# nt4login.ps1 -Name N - logs on as Administrator (blank password) and opens a command prompt
param([Parameter(Mandatory = $true)][string]$Name, [int]$Boot = 75)
$v = Join-Path $PSScriptRoot "vmctl.ps1"
Start-Sleep -Seconds $Boot
& $v keys -Name $Name -Keys "ctrl+alt+delete"
Start-Sleep -Seconds 4
& $v keys -Name $Name -Keys "enter"
Start-Sleep -Seconds 25
& $v keys -Name $Name -Keys "esc"
Start-Sleep -Seconds 2
& $v keys -Name $Name -Keys "ctrl+esc"
Start-Sleep -Seconds 2
& $v keys -Name $Name -Keys "r"
Start-Sleep -Seconds 2
& $v type -Name $Name -Text "cmd"
& $v keys -Name $Name -Keys "enter"
Start-Sleep -Seconds 4
