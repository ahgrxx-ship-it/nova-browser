<#
.SYNOPSIS
  CORE-X Reactor: verified YouTube playback CPU capture for Google Chrome (A/B peer).

.DESCRIPTION
  Mirrors capture-verified.ps1 conditions (same URL, same window rect, same warmup,
  same profiler) so NORT vs Chrome numbers are comparable. Only the Chrome tree
  launched with this run's --user-data-dir is measured and closed.

.EXAMPLE
  powershell -File capture-chrome.ps1 -Url "https://www.youtube.com/watch?v=..." `
    -OutDir docs\reactor\evidence\ab-chrome -DurationSec 60
#>
param(
    [Parameter(Mandatory)][string] $Url,
    [Parameter(Mandatory)][string] $OutDir,
    [int] $DurationSec = 60,
    [int] $WarmupSec = 40,
    [string] $ChromeExe = "C:\Program Files\Google\Chrome\Application\chrome.exe",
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
    target         = 'chrome'
    logical_cpus   = $env:NUMBER_OF_PROCESSORS
    cpu_load_pct   = $cpu.LoadPercentage
    free_mb        = [int]($os.FreePhysicalMemory / 1024)
    foreign_builds = @($builds | ForEach-Object { $_.Name }) -join ','
    duration_sec   = $DurationSec
    warmup_sec     = $WarmupSec
    url            = $Url
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutDir "conditions-$stamp.json") -Encoding UTF8

$userData = Join-Path $env:TEMP "chrome-reactor-$stamp"
New-Item -ItemType Directory -Force -Path $userData | Out-Null

$proc = Start-Process -FilePath $ChromeExe -ArgumentList @(
    "--user-data-dir=`"$userData`"",
    "--no-first-run",
    "--no-default-browser-check",
    "--autoplay-policy=no-user-gesture-required",
    $Url
) -PassThru
$rootPid = $proc.Id
Start-Sleep -Seconds $WarmupSec

function Get-RoleMap {
    $map = @{}
    Get-CimInstance Win32_Process -Filter "Name='chrome.exe'" -ErrorAction SilentlyContinue | ForEach-Object {
        if ($_.CommandLine -notlike "*$userData*") { return }
        $cl = $_.CommandLine
        $role = if ($cl -match '--type=([a-z-]+)') { $Matches[1] } else { 'browser' }
        $map["$($_.ProcessId)"] = $role
    }
    return $map
}

function Get-ProcDump {
    $list = @()
    Get-CimInstance Win32_Process -Filter "Name='chrome.exe'" -ErrorAction SilentlyContinue | ForEach-Object {
        if ($_.CommandLine -notlike "*$userData*") { return }
        $cl = $_.CommandLine
        $role = if ($cl -match '--type=([a-z-]+)') { $Matches[1] } else { 'browser' }
        $list += [pscustomobject]@{ pid = "$($_.ProcessId)"; ppid = "$($_.ParentProcessId)"; role = $role }
    }
    return $list
}

function Save-WindowShot($hwnd, $path) {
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

# Same rect as capture-verified.ps1: 40,40 1000x740
$target = Get-Process -Id $rootPid
[PW]::ShowWindow($target.MainWindowHandle, 9) | Out-Null
[PW]::SetWindowPos($target.MainWindowHandle, [IntPtr]::Zero, 40, 40, 1000, 740, 0x0040) | Out-Null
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

$byPid = @{}
foreach ($p in $procsStart) { $byPid[$p.pid] = $p }
foreach ($p in $procsEnd) { $byPid[$p.pid] = $p }
$procsFile = Join-Path $OutDir "procs-$stamp.json"
@($byPid.Values) | ConvertTo-Json | Set-Content -LiteralPath $procsFile -Encoding UTF8

$shot2 = Join-Path $OutDir "play-after-$stamp.png"
$target.Refresh()
$titleEnd = $target.MainWindowTitle
$got2 = Save-WindowShot $target.MainWindowHandle $shot2

$env:Path += ';C:\Users\Admin\AppData\Local\Programs\Python\Python311'
$agg = Join-Path $OutDir "agg-$stamp.json"
& python $AnalyzerExe $csv --root $rootPid --procs $procsFile --name chrome --json $agg 2>&1 | ForEach-Object { Write-Host $_ }

# shutdown only the chrome tree launched with this user-data-dir
$tree = Get-CimInstance Win32_Process -Filter "Name='chrome.exe'" -ErrorAction SilentlyContinue |
    Where-Object { $_.CommandLine -like "*$userData*" }
foreach ($t in $tree) { Stop-Process -Id $t.ProcessId -Force -ErrorAction SilentlyContinue }

[pscustomobject]@{
    watch_exit   = $watchExit
    shot_before  = if ($got1) { $shot1 } else { '' }
    shot_after   = if ($got2) { $shot2 } else { '' }
    title_start  = $titleStart
    title_end    = $titleEnd
    root_pid     = $rootPid
    user_data    = $userData
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutDir "summary-$stamp.json") -Encoding UTF8

Write-Host "done: shot1=$got1 shot2=$got2 agg=$agg"
