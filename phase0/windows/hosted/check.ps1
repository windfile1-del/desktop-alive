#requires -Version 7.0
param([Parameter(Mandatory)][ValidateSet('lifecycle','shell','window')][string]$Probe)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. "$PSScriptRoot/evidence.ps1"
if (!$IsWindows) { throw 'This gate requires the Windows runner.' }
$exe = if ($Probe -eq 'shell') { '../shell/build/desktop-alive-shell.exe' }
       else { '../lifecycle/build/lifecycle.exe' }
$exe = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot $exe)).Path
if ($Probe -eq 'window') {
    Add-Type -Path "$PSScriptRoot/RunnerSession.cs"
    $state = [RunnerSession]::Check()
    if ($state -cne 'available') {
        Write-Output "::notice::Ordinary GDI window UNAVAILABLE: $state. Not run."
        'result=UNAVAILABLE' >> $env:GITHUB_OUTPUT
        return
    }
}
Invoke-CheckedProbe $Probe $exe
if ($Probe -eq 'window') {
    if ([RunnerSession]::Check() -cne 'available') { throw 'Lost interactive test session.' }
    Write-Output 'PASS ordinary GDI drawing and simulated failure teardown only.'
    'result=PASS' >> $env:GITHUB_OUTPUT
} else {
    Write-Output "PASS $Probe synthetic output and exit status only."
}
