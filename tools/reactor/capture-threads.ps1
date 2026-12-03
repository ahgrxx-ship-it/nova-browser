<#
.SYNOPSIS
  CORE-X Reactor: per-thread CPU sampling of a NORT tree WITH playback verification.

.DESCRIPTION
  Launches an isolated NORT on a watch URL, waits for warmup, screenshots the
  window before, runs tools/reactor/thread_sampler.py over the process tree while
  the video plays, screenshots after, and reports whether the two frames differ
  (playback verified). Conditions (foreign builds, free RAM) are recorded.

.EXAMPLE
  powershell -File capture-threads.ps1 -ExePath <pkg>\NORT.exe `
    -Url "https://www.youtube.com/watch?v=LXb3EKWsInQ&autoplay=1&mute=1" `
    -OutDir docs\reactor\evidence\threads-4k -DurationSec 45
#>
param(
    [Parameter(Mandatory)][string] $ExePath,
    [Parameter(Mandatory)][string] $Url,
    [Parameter(Mandatory)][string] $OutDir,
    [int] $DurationSec = 45,
    [int] $WarmupSec = 40,
    [string] $SamplerExe = ""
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

if (-not $SamplerExe) { $SamplerExe = Join-Path $PSScriptRoot 'thread_sampler.py' }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$env:Path += ';C:\Users\Admin\AppData\Local\Programs\Python\Python311'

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

$storageRoot = Join-Path $env:TEMP "nort-reactor-threads-$stamp"
New-Item -ItemType Directory -Force -Path $storageRoot | Out-Null
$env:NORT_TEST_STORAGE_ROOT = $storageRoot
$env:NORT_TEST_TEMPORARY_CEF = '1'
Remove-Item Env:NORT_TEST_TRACE -ErrorAction SilentlyContinue

$proc = Start-Process -FilePath $ExePath -ArgumentList $Url -PassThru
$rootPid = $proc.Id
Start-Sleep -Seconds $WarmupSec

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

$target = Get-Process -Id $rootPid
[PW]::ShowWindow($target.MainWindowHandle, 9) | Out-Null
[PW]::SetWindowPos($target.MainWindowHandle, [IntPtr]::Zero, 40, 40, 1000, 740, 0x0040) | Out-Null
[PW]::SetForegroundWindow($target.MainWindowHandle) | Out-Null
Start-Sleep -Milliseconds 1200
$shot1 = Join-Path $OutDir "play-before-$stamp.png"
$got1 = Save-WindowShot $target.MainWindowHandle $shot1
$titleStart = (Get-Process -Id $rootPid).MainWindowTitle

$jsonOut = Join-Path $OutDir "threads-$stamp.json"
& python $SamplerExe --root $rootPid --children --interval 0.5 --duration $DurationSec --top 30 --json $jsonOut
$samplerExit = $LASTEXITCODE

$shot2 = Join-Path $OutDir "play-after-$stamp.png"
$target.Refresh()
$titleEnd = $target.MainWindowTitle
$got2 = Save-WindowShot $target.MainWindowHandle $shot2

# playback verification: byte length + SHA of the two frames
$h1 = if ($got1) { (Get-FileHash $shot1 -Algorithm SHA256).Hash } else { '' }
$h2 = if ($got2) { (Get-FileHash $shot2 -Algorithm SHA256).Hash } else { '' }
$frames_differ = ($h1 -ne $h2) -and $got1 -and $got2

if (-not $proc.HasExited) {
    $children = Get-CimInstance Win32_Process -Filter "ParentProcessId=$rootPid" -ErrorAction SilentlyContinue
    foreach ($c in $children) { Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue }
    Stop-Process -Id $rootPid -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2
}

[pscustomobject]@{
    sampler_exit     = $samplerExit
    shot_before      = if ($got1) { $shot1 } else { '' }
    shot_after       = if ($got2) { $shot2 } else { '' }
    frames_differ    = $frames_differ
    title_start      = $titleStart
    title_end        = $titleEnd
    root_pid         = $rootPid
    threads_json     = $jsonOut
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutDir "summary-$stamp.json") -Encoding UTF8

Write-Host "done: frames_differ=$frames_differ threads=$jsonOut"
