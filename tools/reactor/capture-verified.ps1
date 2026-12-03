<#
.SYNOPSIS
  CORE-X Reactor: verified YouTube playback CPU capture (per-role).

.DESCRIPTION
  Launches an isolated NORT instance on a watch URL, waits for playback,
  captures the window content with PrintWindow (unaffected by occlusion),
  records a corex-profiler watch while capturing CEF roles from the process
  tree, then verifies playback again and aggregates per role.

.EXAMPLE
  powershell -File capture-verified.ps1 -ExePath <pkg>\NORT.exe `
    -Url "https://www.youtube.com/watch?v=LXb3EKWsInQ&autoplay=1&mute=1" `
    -OutDir docs\reactor\evidence\yt-4k-verified -DurationSec 60
#>
param(
    [Parameter(Mandatory)][string] $ExePath,
    [Parameter(Mandatory)][string] $Url,
    [Parameter(Mandatory)][string] $OutDir,
    [int] $DurationSec = 60,
    [int] $WarmupSec = 40,
    [switch] $Trace,
    [int] $TraceDelaySec = 25,
    [string] $ProfilerExe = "",
    [string] $AnalyzerExe = ""
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class PW {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int n);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, int nFlags);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hWnd, IntPtr hInsertAfter, int X, int Y, int cx, int cy, uint uFlags);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
}
'@

if (-not $ProfilerExe) {
    $ProfilerExe = Join-Path $PSScriptRoot '..\..\tools\corex-profiler\target\release\corex-profiler.exe'
}
if (-not $AnalyzerExe) {
    $AnalyzerExe = Join-Path $PSScriptRoot 'analyze_watch.py'
}
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'

$builds = @(Get-Process cargo,rustc,cl,link,MSBuild,cmake,ninja -ErrorAction SilentlyContinue)
$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
$os = Get-CimInstance Win32_OperatingSystem
[pscustomobject]@{
    stamp          = $stamp
    logical_cpus   = $env:NUMBER_OF_PROCESSORS
    cpu_load_pct   = $cpu.LoadPercentage
    free_mb        = [int]($os.FreePhysicalMemory / 1024)
    foreign_builds = @($builds | ForEach-Object { $_.Name }) -join ','
    duration_sec   = $DurationSec
    warmup_sec     = $WarmupSec
    url            = $Url
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutDir "conditions-$stamp.json") -Encoding UTF8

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
$rootPid = $proc.Id
Start-Sleep -Seconds $WarmupSec

function Get-RoleMap {
    $map = @{}
    Get-CimInstance Win32_Process -Filter "Name='NORT.exe'" -ErrorAction SilentlyContinue | ForEach-Object {
        $cl = $_.CommandLine
        $role = if ($cl -match '--type=([a-z-]+)') { $Matches[1] }
                elseif ($cl -match '--utility-sub-type=([a-z_.]+)') { $Matches[1] }
                else { 'browser' }
        $map["$($_.ProcessId)"] = $role
    }
    return $map
}

# Full pid/ppid/role snapshot (survives dead pids for the analyzer).
function Get-ProcDump {
    $list = @()
    Get-CimInstance Win32_Process -Filter "Name='NORT.exe'" -ErrorAction SilentlyContinue | ForEach-Object {
        $cl = $_.CommandLine
        $role = if ($cl -match '--type=([a-z-]+)') { $Matches[1] }
                elseif ($cl -match '--utility-sub-type=([a-z_.]+)') { $Matches[1] }
                else { 'browser' }
        $list += [pscustomobject]@{ pid = "$($_.ProcessId)"; ppid = "$($_.ParentProcessId)"; role = $role }
    }
    return $list
}

function Save-WindowShot($hwnd, $path) {
    # CopyFromScreen after SetForegroundWindow: PrintWindow returns stale or
    # foreign content for this app's DirectComposition surface.
    $r = New-Object PW+RECT
    if (-not [PW]::GetWindowRect($hwnd, [ref]$r)) { return $false }
    $w = $r.Right - $r.Left; $h = $r.Bottom - $r.Top
    if ($w -lt 100 -or $h -lt 100) { return $false }
    [PW]::ShowWindow($hwnd, 9) | Out-Null
    [PW]::SetForegroundWindow($hwnd) | Out-Null
    Start-Sleep -Milliseconds 900
    $bmp = New-Object System.Drawing.Bitmap($w, $h)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($r.Left, $r.Top, 0, 0, (New-Object System.Drawing.Size($w, $h)))
    $g.Dispose()
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    return $true
}

# Focus + move to a dedicated screen corner: another NORT window on this
# shared desktop overlaps the default position and poisons CopyFromScreen.
$target = Get-Process -Id $rootPid
[PW]::ShowWindow($target.MainWindowHandle, 9) | Out-Null
[PW]::SetWindowPos($target.MainWindowHandle, [IntPtr]::Zero, 40, 40, 1000, 740, 0x0040) | Out-Null  # SWP_NOACTIVATE|SWP_SHOWWINDOW
[PW]::SetForegroundWindow($target.MainWindowHandle) | Out-Null
Start-Sleep -Milliseconds 1200
$shot1 = Join-Path $OutDir "play-before-$stamp.png"
$got1 = Save-WindowShot $target.MainWindowHandle $shot1

$procsStart = Get-ProcDump
$titleStart = (Get-Process -Id $rootPid).MainWindowTitle
$csv = Join-Path $OutDir "watch-$stamp.csv"
$json = Join-Path $OutDir "watch-$stamp.json"
& $ProfilerExe watch --interval-ms 1000 --duration-sec $DurationSec --top 14 --csv $csv --json $json
$watchExit = $LASTEXITCODE
$procsEnd = Get-ProcDump

# merge (dead pids keep their start record)
$byPid = @{}
foreach ($p in $procsStart) { $byPid[$p.pid] = $p }
foreach ($p in $procsEnd) { $byPid[$p.pid] = $p }
$procsFile = Join-Path $OutDir "procs-$stamp.json"
@($byPid.Values) | ConvertTo-Json | Set-Content -LiteralPath $procsFile -Encoding UTF8

$shot2 = Join-Path $OutDir "play-after-$stamp.png"
$target.Refresh()
$titleEnd = $target.MainWindowTitle
$got2 = Save-WindowShot $target.MainWindowHandle $shot2

# collect trace artifacts from the temporary engine (recursive: lives under profile/)
if ($Trace) {
    Start-Sleep -Seconds 8
    $traceOut = Join-Path $OutDir "trace-$stamp"
    New-Item -ItemType Directory -Force -Path $traceOut | Out-Null
    Get-ChildItem $storageRoot -Recurse -File -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -eq 'trace.json' -or $_.Name -match '^(started|complete|failed-.*)$' } |
        ForEach-Object { Copy-Item $_.FullName $traceOut -Force }
}

$roleStr = ($byPid.Values | Sort-Object {[int]$_.pid} | ForEach-Object { "$($_.pid)=$($_.role)" }) -join ';'

# aggregate per role for the tree rooted at rootPid (uses the run-time dump)
$env:Path += ';C:\Users\Admin\AppData\Local\Programs\Python\Python311'
$agg = Join-Path $OutDir "agg-$stamp.json"
& python $AnalyzerExe $csv --root $rootPid --procs $procsFile --json $agg 2>&1 | ForEach-Object { Write-Host $_ }

# shutdown our instance only
if (-not $proc.HasExited) {
    $children = Get-CimInstance Win32_Process -Filter "ParentProcessId=$rootPid" -ErrorAction SilentlyContinue
    foreach ($c in $children) { Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue }
    Stop-Process -Id $rootPid -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2
}

[pscustomobject]@{
    watch_exit   = $watchExit
    shot_before  = if ($got1) { $shot1 } else { '' }
    shot_after   = if ($got2) { $shot2 } else { '' }
    title_start  = $titleStart
    title_end    = $titleEnd
    roles        = $roleStr
    root_pid     = $rootPid
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutDir "summary-$stamp.json") -Encoding UTF8

Write-Host "done: shot1=$got1 shot2=$got2 agg=$agg"
