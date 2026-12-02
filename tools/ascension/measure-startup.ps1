<#
.SYNOPSIS
  NORT startup phase measurement (Project Ascension A2/B10).

.DESCRIPTION
  Measures, per run: process start -> first main window visible (ms),
  plus settle working-set and kernel CPU time after the window appears.
  The CEF bootstrap relaunches the real browser process, so the window
  is located among all NORT processes whose image lives under the
  package directory (never the user's installed NORT).

  Uses the NORT.liquid marker so measurements run on the independent
  experimental profile ("NORT Liquid Signature").

.EXAMPLE
  powershell -File measure-startup.ps1 -ExePath a\NORT.exe -Label baseline -Runs 5
#>
param(
    [Parameter(Mandatory)][string] $ExePath,
    [Parameter(Mandatory)][string] $Label,
    [int] $Runs = 5,
    [int] $TimeoutMs = 45000,
    [string] $JsonOut = ""
)

$ErrorActionPreference = 'Stop'
$ExePath = (Resolve-Path -LiteralPath $ExePath).Path
$dir = (Split-Path -Parent $ExePath).TrimEnd('\')

# Independent experimental profile (profile root: "NORT Liquid Signature").
$marker = Join-Path $dir 'NORT.liquid'
if (-not (Test-Path -LiteralPath $marker)) {
    Set-Content -LiteralPath $marker -Value 'ascension-experimental-profile' -NoNewline
}

Add-Type -Namespace Win32 -Name Measure -MemberDefinition @'
[DllImport("psapi.dll")] public static extern bool GetProcessMemoryInfo(IntPtr h, out PROCESS_COUNTERS c, int size);
[StructLayout(LayoutKind.Sequential)] public struct PROCESS_COUNTERS {
    public int PageFaultCount; public IntPtr PeakWorkingSetSize; public IntPtr WorkingSetSize;
    public IntPtr QuotaPeakPagedPoolUsage; public IntPtr QuotaPagedPoolUsage;
    public IntPtr QuotaPeakNonPagedPoolUsage; public IntPtr QuotaNonPagedPoolUsage;
    public IntPtr PagefileUsage; public IntPtr PeakPagefileUsage;
}
[DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
[DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
[DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr hWnd, uint msg, IntPtr w, IntPtr l);
'@

$pkgProcesses = {
    Get-Process -Name NORT -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -and $_.Path.StartsWith($dir, [StringComparison]::OrdinalIgnoreCase) }
}

function Close-PackageNort {
    foreach ($p in & $pkgProcesses) {
        if ($p.MainWindowHandle -ne [IntPtr]::Zero) {
            [void][Win32.Measure]::PostMessageW($p.MainWindowHandle, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        }
    }
    $deadline = (Get-Date).AddSeconds(8)
    while ((& $pkgProcesses) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 100 }
    foreach ($p in & $pkgProcesses) { try { $p.Kill() } catch {}; try { $p.WaitForExit(3000) | Out-Null } catch {} }
}

# Remove leftovers from earlier failed attempts.
Close-PackageNort

$results = @()
for ($i = 1; $i -le $Runs; $i++) {
    $t0 = [Diagnostics.Stopwatch]::StartNew()
    $launcher = Start-Process -FilePath $ExePath -PassThru

    # Wait for a visible titled window owned by any package NORT process.
    $owner = $null
    while ($t0.ElapsedMilliseconds -lt $TimeoutMs) {
        Start-Sleep -Milliseconds 25
        $owner = & $pkgProcesses | Where-Object { $_.MainWindowHandle -ne [IntPtr]::Zero } | Select-Object -First 1
        if ($owner) { break }
    }
    if (-not $owner) {
        Write-Warning "run ${i}: no visible window within ${TimeoutMs}ms"
        Close-PackageNort
        $results += [pscustomobject]@{ run = $i; window_ms = -1; ws_settle_kb = -1; cpu_ms = -1 }
        continue
    }
    $windowMs = $t0.ElapsedMilliseconds
    $ownerId = $owner.Id

    # Let CEF finish loading home, then sample working set + kernel CPU time.
    Start-Sleep -Milliseconds 2500
    $wsKb = -1
    $cpuMs = -1
    $sampled = Get-Process -Id $ownerId -ErrorAction SilentlyContinue
    if ($sampled) {
        $h = [Win32.Measure]::OpenProcess(0x0410, $false, [uint32]$ownerId)
        if ($h -ne [IntPtr]::Zero) {
            $c = New-Object Win32.Measure+PROCESS_COUNTERS
            if ([Win32.Measure]::GetProcessMemoryInfo($h, [ref]$c, [Runtime.InteropServices.Marshal]::SizeOf($c))) {
                $wsKb = [int]($c.WorkingSetSize / 1KB)
            }
            [void][Win32.Measure]::CloseHandle($h)
        }
        $sampled.Refresh()
        $cpuMs = [int]$sampled.TotalProcessorTime.TotalMilliseconds
    }

    Close-PackageNort
    $t0.Stop()

    $results += [pscustomobject]@{ run = $i; window_ms = $windowMs; ws_settle_kb = $wsKb; cpu_ms = $cpuMs }
    Write-Host ("[{0}] run {1}: window={2} ms, WS={3} KB, cpu={4} ms" -f $Label, $i, $windowMs, $wsKb, $cpuMs)
    Start-Sleep -Milliseconds 800  # let the system settle between runs
}

$valid = @($results | Where-Object { $_.window_ms -ge 0 })
function Median([int[]] $v) { if (-not $v.Count) { return -1 }; $s = $v | Sort-Object; return $s[[int](($s.Count - 1) / 2)] }
$summary = [pscustomobject]@{
    label = $Label
    exe = $ExePath
    runs = $Runs
    ok = $valid.Count
    window_ms_median = Median @($valid | ForEach-Object { [int]$_.window_ms })
    window_ms_min = if ($valid.Count) { ($valid.window_ms | Measure-Object -Minimum).Minimum } else { -1 }
    window_ms_max = if ($valid.Count) { ($valid.window_ms | Measure-Object -Maximum).Maximum } else { -1 }
    ws_settle_kb_median = Median @($valid | ForEach-Object { [int]$_.ws_settle_kb })
    cpu_ms_median = Median @($valid | ForEach-Object { [int]$_.cpu_ms })
    detail = $results
}
$summary | ConvertTo-Json -Depth 5 | Write-Host
if ($JsonOut) {
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $JsonOut) | Out-Null
    $summary | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $JsonOut -Encoding UTF8
    Write-Host "json: $JsonOut"
}
