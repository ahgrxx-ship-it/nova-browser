<#
.SYNOPSIS
  CORE-X Reactor: YouTube CPU capture with visual playback proof.

.DESCRIPTION
  Launches an isolated NORT instance on a video URL, screenshots the window
  (proof of playback), then records a corex-profiler watch over the tree.
  Trace probe is OFF by default (it adds its own CPU); pass -Trace to enable.

.EXAMPLE
  powershell -File capture-video.ps1 -ExePath <pkg>\NORT.exe `
    -Url "https://www.youtube.com/embed/LXb3EKWsInQ?autoplay=1&mute=1" `
    -OutDir docs\reactor\evidence\yt-4k-1 -DurationSec 60
#>
param(
    [Parameter(Mandatory)][string] $ExePath,
    [Parameter(Mandatory)][string] $Url,
    [Parameter(Mandatory)][string] $OutDir,
    [int] $DurationSec = 60,
    [int] $WarmupSec = 25,
    [switch] $Trace,
    [int] $TraceDelaySec = 15,
    [string] $ProfilerExe = ""
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class Win32Shot {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, int nFlags);
}
'@

$pkg = Split-Path -Parent $ExePath
if (-not $ProfilerExe) {
    $ProfilerExe = Join-Path $PSScriptRoot '..\..\tools\corex-profiler\target\release\corex-profiler.exe'
}
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'

# --- conditions -----------------------------------------------------------
$builds = @(Get-Process cargo,rustc,cl,link,MSBuild,cmake,ninja -ErrorAction SilentlyContinue)
$others = @(Get-Process -Name NORT -ErrorAction SilentlyContinue)
$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
$os = Get-CimInstance Win32_OperatingSystem
[pscustomobject]@{
    stamp             = $stamp
    logical_cpus      = $env:NUMBER_OF_PROCESSORS
    cpu_load_pct      = $cpu.LoadPercentage
    free_mb           = [int]($os.FreePhysicalMemory / 1024)
    foreign_builds    = @($builds | ForEach-Object { $_.Name }) -join ','
    foreign_nort_pids = @($others | ForEach-Object { $_.Id }) -join ','
    duration_sec      = $DurationSec
    warmup_sec        = $WarmupSec
    trace             = [bool]$Trace
    url               = $Url
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutDir "conditions-$stamp.json") -Encoding UTF8

# --- isolated instance ----------------------------------------------------
$storageRoot = Join-Path $env:TEMP "nort-reactor-$stamp"
New-Item -ItemType Directory -Force -Path $storageRoot | Out-Null
$env:NORT_TEST_STORAGE_ROOT = $storageRoot
$env:NORT_TEST_TEMPORARY_CEF = '1'
if ($Trace) {
    $env:NORT_TEST_TRACE = '1'
    $env:NORT_TEST_TRACE_DELAY_SECONDS = "$TraceDelaySec"
} else {
    Remove-Item Env:NORT_TEST_TRACE -ErrorAction SilentlyContinue
    Remove-Item Env:NORT_TEST_TRACE_DELAY_SECONDS -ErrorAction SilentlyContinue
}

$proc = Start-Process -FilePath $ExePath -ArgumentList $Url -PassThru

# --- wait for warmup, then screenshot the window --------------------------
Start-Sleep -Seconds $WarmupSec
$shot = Join-Path $OutDir "playback-$stamp.png"
$got = $false
foreach ($p in @(Get-Process -Name NORT -ErrorAction SilentlyContinue)) {
    if ($p.Id -eq $proc.Id -or $p.StartTime -ge (Get-Date).AddSeconds(-($WarmupSec + 15))) {
        try {
            [Win32Shot]::ShowWindow($p.MainWindowHandle, 9) | Out-Null   # SW_RESTORE
            [Win32Shot]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
            Start-Sleep -Milliseconds 800
            $r = New-Object Win32Shot+RECT
            if ([Win32Shot]::GetWindowRect($p.MainWindowHandle, [ref]$r)) {
                $w = $r.Right - $r.Left; $h = $r.Bottom - $r.Top
                if ($w -gt 50 -and $h -gt 50) {
                    $bmp = New-Object System.Drawing.Bitmap($w, $h)
                    $g = [System.Drawing.Graphics]::FromImage($bmp)
                    $g.CopyFromScreen($r.Left, $r.Top, 0, 0, (New-Object System.Drawing.Size($w, $h)))
                    $bmp.Save($shot, [System.Drawing.Imaging.ImageFormat]::Png)
                    $g.Dispose(); $bmp.Dispose()
                    $got = $true
                }
            }
            break
        } catch { }
    }
}

# --- watch ---------------------------------------------------------------
$csv = Join-Path $OutDir "watch-$stamp.csv"
$json = Join-Path $OutDir "watch-$stamp.json"
& $ProfilerExe watch --interval-ms 1000 --duration-sec $DurationSec --top 12 --csv $csv --json $json
$watchExit = $LASTEXITCODE

# --- optional trace artifacts -------------------------------------------
if ($Trace) {
    Start-Sleep -Seconds 8
    $traceOut = Join-Path $OutDir "trace-$stamp"
    New-Item -ItemType Directory -Force -Path $traceOut | Out-Null
    Get-ChildItem $storageRoot -Recurse -File -Include 'trace.json','started','complete','failed-*' -ErrorAction SilentlyContinue |
        ForEach-Object { Copy-Item $_.FullName $traceOut -Force }
}

# --- shutdown OUR instance only -----------------------------------------
if ($proc -and -not $proc.HasExited) {
    $rootPid = $proc.Id
    $children = Get-CimInstance Win32_Process -Filter "ParentProcessId=$rootPid" -ErrorAction SilentlyContinue
    foreach ($c in $children) { Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue }
    Stop-Process -Id $rootPid -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2
}
$left = @(Get-Process -Name NORT -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne 12564 })
[pscustomobject]@{
    watch_exit    = $watchExit
    screenshot    = if ($got) { $shot } else { '' }
    residual_nort = @($left | ForEach-Object { $_.Id }) -join ','
    storage_root  = $storageRoot
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutDir "summary-$stamp.json") -Encoding UTF8

Write-Host "captured: watch=$csv shot=$got residual=$($left.Count)"
