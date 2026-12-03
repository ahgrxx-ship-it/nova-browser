<#
.SYNOPSIS
  CORE-X Reactor: instrumented YouTube CPU capture for the NORT process tree.

.DESCRIPTION
  Launches an isolated NORT instance (temporary engine via NORT_TEST_STORAGE_ROOT),
  optionally with the bounded Chromium trace probe (NORT_TEST_TRACE), records a
  corex-profiler watch over the whole tree, and logs test conditions so the
  evidence is comparable (other builds running, logical CPUs, load).

.EXAMPLE
  powershell -File capture-youtube.ps1 -ExePath <pkg>\NORT.exe `
    -Url "https://www.youtube.com/embed/jNQXAC9IVRw?autoplay=1&mute=1" `
    -OutDir <dir> -DurationSec 90 -TraceDelaySec 20
#>
param(
    [Parameter(Mandatory)][string] $ExePath,
    [Parameter(Mandatory)][string] $Url,
    [Parameter(Mandatory)][string] $OutDir,
    [int] $DurationSec = 90,
    [int] $TraceDelaySec = 20,
    [string] $ProfilerExe = ""
)

$ErrorActionPreference = 'Stop'
$pkg = Split-Path -Parent $ExePath
if (-not $ProfilerExe) {
    $ProfilerExe = Join-Path $PSScriptRoot '..\..\tools\corex-profiler\target\release\corex-profiler.exe'
}
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'

# --- conditions log -------------------------------------------------------
$builds = @(Get-Process cargo,rustc,cl,link,MSBuild,cmake,ninja -ErrorAction SilentlyContinue)
$others = @(Get-Process -Name NORT -ErrorAction SilentlyContinue)
$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
$os = Get-CimInstance Win32_OperatingSystem
$conditions = [pscustomobject]@{
    stamp              = $stamp
    logical_cpus       = $env:NUMBER_OF_PROCESSORS
    cpu_load_pct       = $cpu.LoadPercentage
    free_mb            = [int]($os.FreePhysicalMemory / 1024)
    foreign_builds     = @($builds | ForEach-Object { $_.Name }) -join ','
    foreign_nort_pids  = @($others | ForEach-Object { $_.Id }) -join ','
    duration_sec       = $DurationSec
    trace_delay_sec    = $TraceDelaySec
}
$conditions | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutDir "conditions-$stamp.json") -Encoding UTF8

# --- isolated instance ----------------------------------------------------
$storageRoot = Join-Path $env:TEMP "nort-reactor-$stamp"
New-Item -ItemType Directory -Force -Path $storageRoot | Out-Null
$env:NORT_TEST_STORAGE_ROOT = $storageRoot
$env:NORT_TEST_TEMPORARY_CEF = '1'   # required by UseTemporaryEngine() (profiles.cpp)
$env:NORT_TEST_TRACE = '1'
$env:NORT_TEST_TRACE_DELAY_SECONDS = "$TraceDelaySec"

$proc = Start-Process -FilePath $ExePath -ArgumentList $Url -PassThru
# let CEF initialize and the page start
Start-Sleep -Seconds 12

# --- process-tree watch ---------------------------------------------------
$csv = Join-Path $OutDir "watch-$stamp.csv"
$json = Join-Path $OutDir "watch-$stamp.json"
& $ProfilerExe watch --interval-ms 1000 --duration-sec $DurationSec --top 12 --csv $csv --json $json
$watchExit = $LASTEXITCODE

Start-Sleep -Seconds 8   # allow the trace stop task to flush

# --- collect --------------------------------------------------------------
$traceDirs = Get-ChildItem $storageRoot -Recurse -Directory -Filter 'nort-trace-*' -ErrorAction SilentlyContinue
$traceInfo = @()
foreach ($d in $traceDirs) {
    $f = Join-Path $d.FullName 'trace.json'
    if (Test-Path $f) { $traceInfo += $f }
    # markers (started/complete/failed-*) are useful evidence too
    $traceInfo += (Get-ChildItem $d.FullName -File | Where-Object Name -ne 'trace.json' | ForEach-Object FullName)
}
# copy artifacts out of the temp engine (it is cleaned on exit)
$traceOut = Join-Path $OutDir "trace-$stamp"
New-Item -ItemType Directory -Force -Path $traceOut | Out-Null
foreach ($t in $traceInfo) { Copy-Item $t $traceOut -Force -ErrorAction SilentlyContinue }

# --- identity snapshot: which PID is which role ---------------------------
$snap = Join-Path $OutDir "snapshot-$stamp.json"
& $ProfilerExe snapshot --tree --json $snap | Out-Null

# --- shutdown: only OUR instance -----------------------------------------
if ($proc -and -not $proc.HasExited) {
    $rootPid = $proc.Id
    # CEF children are the same image; close by our root's descendants + root
    $children = Get-CimInstance Win32_Process -Filter "ParentProcessId=$rootPid" -ErrorAction SilentlyContinue
    foreach ($c in $children) { Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue }
    Stop-Process -Id $rootPid -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2
}
$left = @(Get-Process -Name NORT -ErrorAction SilentlyContinue)
[pscustomobject]@{
    watch_exit   = $watchExit
    trace_files  = ($traceInfo -join ';')
    residual_nort = @($left | ForEach-Object { $_.Id }) -join ','
    storage_root = $storageRoot
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutDir "summary-$stamp.json") -Encoding UTF8

Write-Host "captured: watch=$csv traces=$($traceInfo.Count) residual=$($left.Count)"
