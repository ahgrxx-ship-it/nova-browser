# NORT Browser — CPU/GPU measurement harness (Windows 11).
#
# Reproducible numbers for the PROJECT LIMITLESS SINGULARITY objectives:
# sustained CPU during YouTube playback, idle CPU, startup time and memory.
# Nothing here throttles NORT: it only measures the real, unmodified build.
#
# Usage (PowerShell, from spikes\cef-shell):
#   .\tests\bench\windows_cpu.ps1 -Exe .\build\Release\nort.exe -Scenario youtube -Seconds 90
#   .\tests\bench\windows_cpu.ps1 -Scenario idle -Seconds 120
#   .\tests\bench\windows_cpu.ps1 -Scenario tabs -Seconds 60   # tab-switch cost
#   .\tests\bench\windows_cpu.ps1 -Scenario startup
#
# Requires Windows 11 + PowerShell 7 (or 5.1). No modules, no paid tools.
# Results: tests\bench\results\<scenario>-<timestamp>.csv and a printed summary.
# WPR/ETW capture is optional and only attempted when wpr.exe exists.

[CmdletBinding()]
param(
  [string]$Exe = ".\build\Release\nort.exe",
  [ValidateSet("idle", "youtube", "startup", "tabs")]
  [string]$Scenario = "youtube",
  [int]$Seconds = 90,
  [string]$OutDir = ".\tests\bench\results"
)

$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$csv = Join-Path $OutDir "$Scenario-$stamp.csv"

function Get-NortProcesses {
  # Sum over the browser process and every Chromium child (renderer, GPU,
  # network, utility). Measuring only the parent hides most of the cost.
  Get-CimInstance Win32_Process |
    Where-Object { $_.ExecutablePath -and ($_.ExecutablePath -ieq (Resolve-Path $Exe).Path) } |
    Select-Object ProcessId, ParentProcessId, Name
}

function Get-ProcessTree([int]$RootId) {
  $all = Get-CimInstance Win32_Process | Select-Object ProcessId, ParentProcessId
  $tree = New-Object System.Collections.Generic.List[int]
  $queue = New-Object System.Collections.Generic.Queue[int]
  $queue.Enqueue($RootId)
  while ($queue.Count -gt 0) {
    $id = $queue.Dequeue()
    if ($tree.Contains($id)) { continue }
    $tree.Add($id)
    foreach ($child in $all | Where-Object { $_.ParentProcessId -eq $id }) {
      $queue.Enqueue([int]$child.ProcessId)
    }
  }
  return $tree
}

function Get-Sample([int[]]$Ids) {
  $cpu = 0.0
  $working = 0L
  $private = 0L
  foreach ($id in $Ids) {
    $p = Get-Process -Id $id -ErrorAction SilentlyContinue
    if ($null -eq $p) { continue }
    $cpu += $p.CPU
    $working += $p.WorkingSet64
    $private += $p.PrivateMemorySize64
  }
  [pscustomobject]@{
    CpuSeconds = $cpu
    WorkingSetMB = [math]::Round($working / 1MB, 1)
    PrivateMB = [math]::Round($private / 1MB, 1)
    Processes = $Ids.Count
  }
}

# CefInitialize needs the full runtime folder (sandbox + locales + libcef).
if (-not (Test-Path $Exe)) { throw "Build not found: $Exe" }
$Exe = (Resolve-Path $Exe).Path
$runtime = Split-Path $Exe

# A fixed, comparable page set: one light page plus the video used in the
# 30.1% report. Override with -Url on the command line if needed.
$url = switch ($Scenario) {
  "youtube" { "https://www.youtube.com/watch?v=aqz-KE-bpKQ" }  # Big Buck Bunny, 1080p
  "idle"    { "about:blank" }
  # Eight identical light pages, so switching between tabs isolates the shell's
  # own per-switch work (relayout, strip repaint, state sync) from page cost.
  "tabs"    { "https://example.com/" }
  default   { $null }
}

$wpr = Get-Command wpr.exe -ErrorAction SilentlyContinue
$etl = Join-Path $OutDir "$Scenario-$stamp.etl"
if ($wpr -and $Scenario -ne "startup") {
  # CPU sampling + GPU + file I/O, the profiles WPA needs for this analysis.
  & $wpr.Source -start CPU -start GPU -start FileIO -filemode 2>$null | Out-Null
}

$startup = [System.Diagnostics.Stopwatch]::StartNew()
if ($url) {
  $root = Start-Process -FilePath $Exe -ArgumentList $url -WorkingDirectory $runtime -PassThru
} else {
  $root = Start-Process -FilePath $Exe -WorkingDirectory $runtime -PassThru
}

# Wait for the browser process to exist and for its renderer children.
$deadline = (Get-Date).AddSeconds(30)
do {
  Start-Sleep -Milliseconds 200
  $tree = Get-ProcessTree $root.Id
} while ($tree.Count -lt 3 -and (Get-Date) -lt $deadline)
$firstWindow = $startup.Elapsed.TotalMilliseconds

$rows = New-Object System.Collections.Generic.List[object]
$warmup = if ($Scenario -eq "startup") { 3 } else { 10 }
Start-Sleep -Seconds $warmup

if ($Scenario -eq "tabs") {
  # Ctrl+T and a typed URL are the only way to add tabs without test hooks; the
  # same eight pages keep every iteration comparable.
  Add-Type -AssemblyName System.Windows.Forms
  $null = (New-Object -ComObject WScript.Shell).AppActivate($root.Id)
  for ($i = 2; $i -le 8; $i++) {
    [System.Windows.Forms.SendKeys]::SendWait("^t")
    Start-Sleep -Milliseconds 300
    [System.Windows.Forms.SendKeys]::SendWait("https://example.com/?n=$i")
    [System.Windows.Forms.SendKeys]::SendWait("{ENTER}")
    Start-Sleep -Milliseconds 700
  }
  Start-Sleep -Seconds 3
}

$t0 = Get-Sample $tree
$prevStamp = [System.Diagnostics.Stopwatch]::GetTimestamp()
$clock = [System.Diagnostics.Stopwatch]::StartNew()
while ($clock.Elapsed.TotalSeconds -lt $Seconds) {
  Start-Sleep -Seconds 1
  if ($Scenario -eq "tabs") { [System.Windows.Forms.SendKeys]::SendWait("^{TAB}") }
  $now = Get-Sample $tree
  if ($now.Processes -eq 0) { break }
  # CPU deltas come from PerfCounter-style totals; scale by the real interval
  # so a slow Get-Process pass cannot inflate the percentage.
  $stamp = [System.Diagnostics.Stopwatch]::GetTimestamp()
  $interval = ($stamp - $prevStamp) / [double][System.Diagnostics.Stopwatch]::Frequency
  $prevStamp = $stamp
  if ($interval -lt 0.2) { $interval = 0.2 }
  $cores = 100.0 * ($now.CpuSeconds - $t0.CpuSeconds) / $interval
  $rows.Add([pscustomobject]@{
      Elapsed = [math]::Round($clock.Elapsed.TotalSeconds, 0)
      CpuPercent = [math]::Round($cores / [Environment]::ProcessorCount, 2)  # whole-machine share
      CpuPercentOfCores = [math]::Round($cores, 2)
      WorkingSetMB = $now.WorkingSetMB
      PrivateMB = $now.PrivateMB
      Processes = $now.Processes
    })
  $t0 = $now
}
$clock.Stop()

$before = Get-Sample $tree
if ($wpr -and $Scenario -ne "startup") {
  & $wpr.Source -stop -filemode 2>$null | Out-Null
  if (Test-Path $etl) { Write-Host "ETL: $etl" }
}

$rows | Export-Csv -NoTypeInformation -Path $csv
$cpuValues = @($rows | ForEach-Object { $_.CpuPercentOfCores })
if ($cpuValues.Count -eq 0) { throw "No samples collected; NORT exited before the measurement window." }
$summary = [pscustomobject]@{
  Scenario = $Scenario
  Seconds = $Seconds
  FirstWindowMs = [math]::Round($firstWindow, 0)
  CpuMedianPercent = [math]::Round(($cpuValues | Sort-Object)[[int]($cpuValues.Count / 2)], 2)
  CpuP95Percent = [math]::Round(($cpuValues | Sort-Object)[[int]($cpuValues.Count * 0.95)], 2)
  CpuMaxPercent = [math]::Round(($cpuValues | Measure-Object -Maximum).Maximum, 2)
  PrivatePeakMB = ($rows | Measure-Object -Property PrivateMB -Maximum).Maximum
  WorkingPeakMB = ($rows | Measure-Object -Property WorkingSetMB -Maximum).Maximum
  Processes = $before.Processes
  Csv = $csv
}
$summary | Format-List

Write-Host ""
Write-Host "Reference hardware: Ryzen 5 3500 (6C/12T), GTX 1650, 16 GB, Win11, 144 Hz."
Write-Host "Target: sustained CPU during YouTube below 15% of the machine (CpuPercent column)."
Write-Host "Close every other app before measuring; run each scenario twice and compare."
