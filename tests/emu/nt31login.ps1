# nt31login.ps1 -Name N - logs on to Windows NT 3.1 as Administrator (blank password) and opens
# a command prompt from Program Manager (File, Run, "cmd")
param([Parameter(Mandatory = $true)][string]$Name, [int]$Boot = 110)
$v = Join-Path $PSScriptRoot "vmctl.ps1"
Start-Sleep -Seconds $Boot
& $v keys -Name $Name -Keys "ctrl+alt+delete"
Start-Sleep -Seconds 5
# the username is remembered after the first logon; focus starts on Password then
& $v keys -Name $Name -Keys "enter"
Start-Sleep -Seconds 30
& $v keys -Name $Name -Keys "alt+f,r"
Start-Sleep -Seconds 3
& $v type -Name $Name -Text "cmd"
& $v keys -Name $Name -Keys "enter"
Start-Sleep -Seconds 6
