# Exact evidence contracts. Do not print unvalidated native output.
function Assert-ProbeEvidence {
    param([ValidateSet('lifecycle','shell','window')][string]$Probe,
          [int]$Code, [string]$Stdout, [string]$Stderr)
    $text = $Stdout.Replace("`r`n", "`n")
    if ($Stderr.Length -ne 0) { throw "$Probe emitted unexpected stderr." }
    if ($Probe -eq 'window') {
        # Only a known ordinary-window transcript qualifies. Metadata stays in memory.
        $rect = '-?[0-9]+(?:,-?[0-9]+){3}'
        $pattern = @(
            '\ABEGIN mode=window max_ms=60000 simulated_fault=1'
            'OS build=(?:[0-9]+\.[0-9]+ pid=[0-9]+|unknown)'
            "(?:MONITOR index=(?<index>[0-9]+) primary=(?<primary>[01]) rect=$rect work=$rect dpi=[1-9][0-9]*\n){1,16}TARGET monitor=(?<target>[0-9]+)"
            'READY mode=window dpi=[1-9][0-9]* paints=(?<first>[1-9][0-9]*) \(GDI only; not a visibility or input pass\)'
            'SIMULATED renderer-failure \(no external process\)'
            'PUMP elapsed_ms=(?<ms>[0-9]+)'
            'EXIT reason=render-failed paints=(?<last>[1-9][0-9]*) local_inputs=0 teardown=clean reconnect=never\n\z'
        ) -join "\n"
        $match = [regex]::Match($text, $pattern)
        $g = $match.Groups
        if ($Code -ne 4 -or !$match.Success -or
            [long]$g['ms'].Value -lt 3000 -or [long]$g['ms'].Value -gt 5000 -or
            [long]$g['last'].Value -lt [long]$g['first'].Value) {
            throw "Invalid ordinary-window fault or cleanup evidence (exit $Code)."
        }
        # The ordinary command does not override the default primary monitor.
        $primary = -1
        for ($i = 0; $i -lt $g['index'].Captures.Count; ++$i) {
            if ($g['index'].Captures[$i].Value -cne [string]$i) { throw 'Unexpected monitor index.' }
            if ($g['primary'].Captures[$i].Value -ceq '1') {
                if ($primary -ge 0) { throw 'Multiple primary monitors.' }
                $primary = $i
            }
        }
        if ($primary -lt 0 -or $g['target'].Value -cne [string]$primary) {
            throw 'Missing primary monitor or inconsistent target.'
        }
        return
    }
    $expected = if ($Probe -eq 'lifecycle') {
        'PASS simulated-only checks=1257 cli, mixed-DPI placement, host replacement, visibility, fault, input, teardown policy. No Windows GUI test.'
    } else {
        'SYNTHETIC total=8 files=4 folders=1 shortcuts=0 virtual=2 unknown=1 blocked=6 retained=2' + "`n" +
        'SELF_TEST PASS inventory,shortcuts,virtual,rename,replacement,aliases,metadata,observer_loss,explorer_restart,stale,replay,exactly_once'
    }
    if ($Code -ne 0 -or ![string]::Equals($text, $expected + "`n", [StringComparison]::Ordinal)) {
        throw "Invalid $Probe synthetic evidence (exit $Code)."
    }
}

function Invoke-CheckedProbe {
    param([ValidateSet('lifecycle','shell','window')][string]$Probe, [string]$Exe)
    $p = [Diagnostics.Process]::new()
    try {
        $p.StartInfo.FileName = $Exe
        $p.StartInfo.UseShellExecute = $false
        $p.StartInfo.RedirectStandardOutput = $true
        $p.StartInfo.RedirectStandardError = $true
        if ($Probe -eq 'window') {
            $p.StartInfo.ArgumentList.Add('--window')
            $p.StartInfo.ArgumentList.Add('--simulate-renderer-failure')
        } else {
            $p.StartInfo.ArgumentList.Add('--self-test')
        }
        if (!$p.Start()) { throw "Could not start $Probe." }
        $stdout = $p.StandardOutput.ReadToEndAsync()
        $stderr = $p.StandardError.ReadToEndAsync()
        if (!$p.WaitForExit(20000)) {
            $p.Kill() # only this child, via its original process object
            throw "$Probe timed out."
        }
        if (!$stdout.Wait(2000) -or !$stderr.Wait(2000)) { throw 'Native output did not close.' }
        Assert-ProbeEvidence $Probe $p.ExitCode $stdout.Result $stderr.Result
    } finally { $p.Dispose() }
}
