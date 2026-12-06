#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateRange(1, 60)]
    [int]$SampleSeconds = 2,

    [ValidateRange(1, 120)]
    [int]$TimeoutSeconds = 15
)

$ErrorActionPreference = 'Stop'
if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'Run this verifier on Windows in an interactive user session.'
}

$probePath = Join-Path $PSScriptRoot 'desktop-alive-native-probe.exe'
if (-not (Test-Path -LiteralPath $probePath -PathType Leaf)) {
    throw "Missing $probePath. Build the native probe with build.cmd first."
}

if (-not ('DesktopAlive.MarkerWindow' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Text;

namespace DesktopAlive
{
    public static class MarkerWindow
    {
        [DllImport("user32.dll", ExactSpelling = true)]
        private static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint processId);

        [DllImport("user32.dll", ExactSpelling = true)]
        private static extern IntPtr GetAncestor(IntPtr hwnd, uint flags);

        [DllImport("user32.dll", ExactSpelling = true, CharSet = CharSet.Unicode)]
        private static extern int GetClassNameW(IntPtr hwnd, StringBuilder name, int length);

        [DllImport("user32.dll", ExactSpelling = true, SetLastError = true)]
        private static extern bool PostMessageW(IntPtr hwnd, uint message, UIntPtr wParam, IntPtr lParam);

        public static bool Matches(IntPtr hwnd, uint expectedProcessId)
        {
            const uint GA_ROOTOWNER = 3;
            uint processId;
            if (hwnd == IntPtr.Zero ||
                GetWindowThreadProcessId(hwnd, out processId) == 0 ||
                processId != expectedProcessId ||
                GetAncestor(hwnd, GA_ROOTOWNER) != hwnd)
                return false;

            var name = new StringBuilder(64);
            return GetClassNameW(hwnd, name, name.Capacity) != 0 &&
                name.ToString() == "DesktopAliveProbe";
        }

        public static void Post(IntPtr hwnd, uint expectedProcessId, uint message, uint key)
        {
            if (!Matches(hwnd, expectedProcessId))
                throw new InvalidOperationException("The target window no longer matches the spawned probe.");

            var lParam = message == 0x0100 ? new IntPtr(1) : IntPtr.Zero;
            if (!PostMessageW(hwnd, message, new UIntPtr(key), lParam))
                throw new Win32Exception(Marshal.GetLastWin32Error());
        }
    }
}
'@
}

function Get-ProbeWindow {
    $probe.Refresh()
    if (-not $probe.HasExited) {
        $candidate = $probe.MainWindowHandle
        if ([DesktopAlive.MarkerWindow]::Matches($candidate, $probeId)) {
            return $candidate
        }
    }
}

function Read-ProbeOutput {
    while ($null -ne $output.Pending -and $output.Pending.IsCompleted) {
        $line = $output.Pending.GetAwaiter().GetResult()
        $output.Pending = $null
        if ($null -ne $line) {
            $output.Lines.Add($line)
            $output.Pending = $probe.StandardOutput.ReadLineAsync()
        }
    }
}

function Wait-ProbeCondition {
    param([string]$Description, [scriptblock]$Condition)

    $timer = [Diagnostics.Stopwatch]::StartNew()
    do {
        Read-ProbeOutput
        $result = & $Condition
        if ($null -ne $result) {
            return $result
        }
        if ($probe.HasExited -and $null -eq $output.Pending) {
            throw "Probe exited with code $($probe.ExitCode) while waiting for $Description."
        }
        Start-Sleep -Milliseconds 50
    } while ($timer.Elapsed.TotalSeconds -lt $TimeoutSeconds)
    throw "Timed out waiting for $Description."
}

function Get-ProbeMarker {
    param([string]$Kind, [int]$StartAt)

    for ($i = $StartAt; $i -lt $output.Lines.Count; $i++) {
        if ($output.Lines[$i] -cmatch "^$Kind time_ms=\d+ dpi=\d+ parent=\S+ presents=(\d+) mock_double_clicks=\d+$") {
            return [pscustomobject]@{ Index = $i; Presents = [uint64]$Matches[1] }
        }
    }
}

function Stop-SpawnedProbe {
    if ($probe.HasExited) {
        return
    }
    try {
        $cleanupWindow = Get-ProbeWindow
        if ($null -ne $cleanupWindow) {
            [DesktopAlive.MarkerWindow]::Post($cleanupWindow, $probeId, 0x0010, 0) # WM_CLOSE
            if ($probe.WaitForExit(2000)) {
                return
            }
        }
    } catch {
        Write-Warning "Graceful cleanup failed for probe PID $probeId. $_"
    }
    if (-not $probe.HasExited) {
        Write-Warning "Forcing the spawned probe PID $probeId to exit."
        $probe.Kill()
        if (-not $probe.WaitForExit(2000)) {
            throw "The spawned probe PID $probeId did not exit after termination."
        }
    }
}

$probe = [Diagnostics.Process]::new()
$probe.StartInfo.FileName = $probePath
$probe.StartInfo.WorkingDirectory = $PSScriptRoot
$probe.StartInfo.UseShellExecute = $false
$probe.StartInfo.CreateNoWindow = $true
$probe.StartInfo.RedirectStandardOutput = $true
$probe.StartInfo.RedirectStandardError = $true
$output = @{ Lines = [Collections.Generic.List[string]]::new(); Pending = $null }
$started = $false
$stderrTask = $null

try {
    $started = $probe.Start()
    if (-not $started) {
        throw 'The native probe could not be started.'
    }
    $probeId = $probe.Id
    $null = $probe.Handle # Retain the original process handle for cleanup.
    $output.Pending = $probe.StandardOutput.ReadLineAsync()
    $stderrTask = $probe.StandardError.ReadToEndAsync()

    $hwnd = Wait-ProbeCondition 'the spawned probe window' { Get-ProbeWindow }
    Start-Sleep -Seconds $SampleSeconds
    [DesktopAlive.MarkerWindow]::Post($hwnd, $probeId, 0x0100, 0x50) # WM_KEYDOWN, P
    $paused = Wait-ProbeCondition 'PAUSED' { Get-ProbeMarker PAUSED 0 }

    Start-Sleep -Seconds $SampleSeconds
    [DesktopAlive.MarkerWindow]::Post($hwnd, $probeId, 0x0100, 0x50)
    $resumed = Wait-ProbeCondition 'RESUMED' { Get-ProbeMarker RESUMED ($paused.Index + 1) }

    Start-Sleep -Seconds $SampleSeconds
    [DesktopAlive.MarkerWindow]::Post($hwnd, $probeId, 0x0100, 0x1B) # VK_ESCAPE
    $exited = Wait-ProbeCondition 'EXIT' { Get-ProbeMarker EXIT ($resumed.Index + 1) }
    if (-not $probe.WaitForExit($TimeoutSeconds * 1000)) {
        throw 'Probe logged EXIT but the process did not exit.'
    }
    if ($probe.ExitCode -ne 0) {
        throw "Probe exited with code $($probe.ExitCode)."
    }
    if (-not ($output.Lines -cmatch '^READY D3D11/DXGI flip-discard adapter=\S')) {
        throw 'The probe did not report READY.'
    }
    if (-not $stderrTask.Wait($TimeoutSeconds * 1000)) {
        throw 'Timed out collecting probe stderr.'
    }
    if ($stderrTask.GetAwaiter().GetResult().Length -ne 0) {
        throw 'The probe reported errors on stderr.'
    }
    if ($paused.Presents -eq 0) {
        throw 'No successful Presents before pause.'
    }
    if ($resumed.Presents -ne $paused.Presents) {
        throw "Present count changed while paused ($($paused.Presents) to $($resumed.Presents))."
    }
    if ($exited.Presents -le $resumed.Presents) {
        throw "Present count did not increase after resume ($($resumed.Presents) to $($exited.Presents))."
    }
} finally {
    if ($started) {
        try {
            Stop-SpawnedProbe
        } catch {
            Write-Warning "Cleanup failed for probe PID $probeId. $_"
        }
        try {
            $drainTimer = [Diagnostics.Stopwatch]::StartNew()
            while ($null -ne $output.Pending -and $drainTimer.ElapsedMilliseconds -lt 2000) {
                Read-ProbeOutput
                if ($null -ne $output.Pending) {
                    Start-Sleep -Milliseconds 25
                }
            }
            if ($null -ne $output.Pending) {
                Write-Warning 'Probe stdout did not close during cleanup.'
            }
            if ($null -ne $stderrTask) {
                if ($stderrTask.Wait(2000)) {
                    $stderr = $stderrTask.GetAwaiter().GetResult()
                    if ($stderr.Length -ne 0) {
                        Write-Warning ("Probe stderr" + [Environment]::NewLine + $stderr.TrimEnd())
                    }
                } else {
                    Write-Warning 'Probe stderr did not close during cleanup.'
                }
            }
        } catch {
            Write-Warning "Could not finish collecting probe output. $_"
        }
        $output.Lines | Write-Output
    }
    $probe.Dispose()
}

Write-Output "PASS for PID $probeId. Successful Presents at pause $($paused.Presents), resume $($resumed.Presents), exit $($exited.Presents)."
