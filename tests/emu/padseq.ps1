# padseq.ps1 -State FILE -Seq "b,a,y" [-Conn 1] [-Hold ms] [-Gap ms]
# presses the buttons of an emulated pad one after another by rewriting the LPTPAD state file
param(
    [Parameter(Mandatory = $true)][string]$State,
    [Parameter(Mandatory = $true)][string]$Seq,
    [string]$Conn = "1",
    [int]$Hold = 1500,
    [int]$Gap = 1500
)
foreach ($b in ($Seq -split ',')) {
    Set-Content -Path $State -Value "$Conn $($b.Trim())" -Encoding ASCII
    Start-Sleep -Milliseconds $Hold
    Set-Content -Path $State -Value "$Conn -" -Encoding ASCII
    Start-Sleep -Milliseconds $Gap
}
