<#
.SYNOPSIS
  Interleaved A/B startup measurement for two NORT packages (A2).

.DESCRIPTION
  CORE-X lesson: sequential runs of the same binary bias the comparison
  (first run cold, thermal/memory state drift). This script alternates
  baseline/optimized runs (ABAB...) and reports medians per label.

.EXAMPLE
  powershell -File measure-ab-startup.ps1 -PackageA pkg\baseline -PackageB pkg\optimized -LabelA baseline -LabelB thin-cgu1 -Rounds 5
#>
param(
    [Parameter(Mandatory)][string] $PackageA,
    [Parameter(Mandatory)][string] $PackageB,
    [Parameter(Mandatory)][string] $LabelA,
    [Parameter(Mandatory)][string] $LabelB,
    [int] $Rounds = 5,
    [string] $JsonOut = ""
)

$ErrorActionPreference = 'Stop'
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$measure = Join-Path $scriptDir 'measure-startup.ps1'

$all = @()
for ($r = 1; $r -le $Rounds; $r++) {
    foreach ($side in @(@{ pkg = $PackageA; label = $LabelA }, @{ pkg = $PackageB; label = $LabelB })) {
        $exe = Join-Path $side.pkg 'NORT.exe'
        $tmp = Join-Path $env:TEMP ("nort-ab-{0}-{1}.json" -f $side.label, $r)
        & powershell -NoProfile -ExecutionPolicy Bypass -File $measure -ExePath $exe -Label $side.label -Runs 1 -JsonOut $tmp | Out-Null
        if ($LASTEXITCODE -ne 0) { Write-Warning "round $r ($($side.label)) failed: $LASTEXITCODE"; continue }
        $j = Get-Content $tmp -Raw | ConvertFrom-Json
        $all += [pscustomobject]@{
            round = $r; label = $side.label
            window_ms = $j.window_ms_median; ws_kb = $j.ws_settle_kb_median; cpu_ms = $j.cpu_ms_median
        }
        Remove-Item $tmp -ErrorAction SilentlyContinue
    }
}

function Median($v) { $s = @($v | Sort-Object); if (-not $s.Count) { return -1 }; $s[[int](($s.Count - 1) / 2)] }
$summary = @()
foreach ($label in @($LabelA, $LabelB)) {
    $rows = @($all | Where-Object { $_.label -eq $label -and $_.window_ms -ge 0 })
    $summary += [pscustomobject]@{
        label = $label; rounds = $rows.Count
        window_ms_median = Median @($rows.window_ms)
        window_ms_min = if ($rows.Count) { ($rows.window_ms | Measure-Object -Minimum).Minimum } else { -1 }
        ws_kb_median = Median @($rows.ws_kb)
        cpu_ms_median = Median @($rows.cpu_ms)
    }
}
$result = [pscustomobject]@{ summary = $summary; detail = $all }
$result | ConvertTo-Json -Depth 5 | Write-Host
if ($JsonOut) {
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $JsonOut) | Out-Null
    $result | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $JsonOut -Encoding UTF8
    Write-Host "json: $JsonOut"
}
