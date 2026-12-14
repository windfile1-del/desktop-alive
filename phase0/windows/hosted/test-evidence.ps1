#requires -Version 7.0
# Parser fixtures only: no native launch, no Windows API calls.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. "$PSScriptRoot/evidence.ps1"
$life = 'PASS simulated-only checks=1257 cli, mixed-DPI placement, host replacement, visibility, fault, input, teardown policy. No Windows GUI test.' + "`n"
$shellText = @(
    'SYNTHETIC total=8 files=4 folders=1 shortcuts=0 virtual=2 unknown=1 blocked=6 retained=2'
    'SELF_TEST PASS inventory,shortcuts,virtual,rename,replacement,aliases,metadata,observer_loss,explorer_restart,stale,replay,exactly_once'
    ''
) -join "`r`n"
$window = @(
    'BEGIN mode=window max_ms=60000 simulated_fault=1'
    'OS build=26100.1 pid=888'
    'MONITOR index=0 primary=1 rect=0,0,1920,1080 work=0,0,1920,1040 dpi=96'
    'MONITOR index=1 primary=0 rect=-2560,0,0,1440 work=-2560,0,0,1400 dpi=144'
    'TARGET monitor=0'
    'READY mode=window dpi=96 paints=2 (GDI only; not a visibility or input pass)'
    'SIMULATED renderer-failure (no external process)'
    'PUMP elapsed_ms=3010'
    'EXIT reason=render-failed paints=3 local_inputs=0 teardown=clean reconnect=never'
    ''
) -join "`r`n"
Assert-ProbeEvidence lifecycle 0 $life ''
Assert-ProbeEvidence shell 0 $shellText ''
Assert-ProbeEvidence window 4 $window ''
$otherPrimary = $window.Replace('index=0 primary=1','index=0 primary=0').
    Replace('index=1 primary=0','index=1 primary=1').Replace('TARGET monitor=0','TARGET monitor=1')
Assert-ProbeEvidence window 4 ($otherPrimary.Replace('3010','3000')) ''
Assert-ProbeEvidence window 4 ($window.Replace('3010','5000')) ''
function Must-Reject ($probe, $code, $text, $err = '') {
    try { Assert-ProbeEvidence $probe $code $text $err }
    catch { return }
    throw "Accepted invalid $probe evidence."
}
Must-Reject lifecycle 0 ($life.Replace('1257','1'))
Must-Reject lifecycle 1 $life
Must-Reject shell 0 ($shellText.Replace('retained=2','retained=1'))
Must-Reject shell 0 ($shellText + "other`n")
Must-Reject shell 0 $shellText 'unexpected stderr'
Must-Reject window 0 $window
Must-Reject window 4 ($window.Replace('simulated_fault=1','simulated_fault=0'))
Must-Reject window 4 ($window.Replace('mode=window','mode=desktop'))
Must-Reject window 4 ($window.Replace('paints=3','paints=1'))
Must-Reject window 4 ($window.Replace('3010','1'))
Must-Reject window 4 ($window.Replace('teardown=clean','teardown=unconfirmed'))
Must-Reject window 4 ($window.Replace('local_inputs=0','local_inputs=1'))
Must-Reject window 4 ($window.Replace('SIMULATED','UNEXPECTED'))
Must-Reject window 4 ($window + "PREFLIGHT`n")
Must-Reject window 4 ($window.Replace('TARGET monitor=0','TARGET monitor=55'))
Must-Reject window 4 ($window.Replace('TARGET monitor=0','TARGET monitor=1'))
Must-Reject window 4 ($window.Replace('primary=1','primary=0'))
Must-Reject window 4 ($window.Replace('primary=0','primary=1'))
Must-Reject window 4 ($window.Replace('index=1','index=0'))
Must-Reject window 4 ($window.Replace('3010','19990'))
Must-Reject window 4 ($window.Replace('3010','5001'))
Must-Reject window 4 ($window.Replace('3010','2999'))
'PASS evidence parser: 5 synthetic transcripts and 22 rejection cases; no Windows run.'
