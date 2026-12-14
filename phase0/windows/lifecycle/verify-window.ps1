#requires -Version 5.1
# Never requests inspection or desktop mode, never sends input.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT -or
    -not [Environment]::UserInteractive -or (Get-Process -Id $PID).SessionId -eq 0) {
    throw 'Use an interactive Windows test session.'
}
$exe = Join-Path $PSScriptRoot 'build\lifecycle.exe'
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Run build.cmd first.' }

& $exe --self-test
if ($LASTEXITCODE -ne 0) { throw 'Policy checks failed.' }
$lines = @(& $exe --window --simulate-renderer-failure)
$code = $LASTEXITCODE
$lines
if ($code -ne 4 -or
    -not ($lines -cmatch '^BEGIN mode=window max_ms=60000 simulated_fault=1$') -or
    -not ($lines -cmatch '^READY mode=window dpi=[1-9]\d* paints=[1-9]\d* ') -or
    -not ($lines -cmatch '^SIMULATED renderer-failure ') -or
    -not ($lines -cmatch '^EXIT reason=render-failed paints=[1-9]\d* local_inputs=\d+ teardown=clean reconnect=never$') -or
    ($lines -cmatch '^(SHELL|PREFLIGHT|CANDIDATE) ')) {
    throw "Ordinary-window simulated fault did not cleanly exit (code $code)."
}
'PASS ordinary-window GDI draw and simulated fault teardown only.'
