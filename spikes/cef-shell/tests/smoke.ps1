param(
    [Parameter(Mandatory)]
    [string] $Package,
    [Parameter(Mandatory)]
    [string] $FixtureRoot
)

$ErrorActionPreference = 'Stop'
$Package = (Resolve-Path -LiteralPath $Package).Path
$exe = Join-Path $Package 'nort-spike.exe'
$oldTemp = $env:TEMP
$oldTmp = $env:TMP
New-Item -ItemType Directory -Path $FixtureRoot | Out-Null
$FixtureRoot = (Resolve-Path -LiteralPath $FixtureRoot).Path
$env:TEMP = $env:TMP = $FixtureRoot
try {
    foreach ($attempt in 1..2) {
        $process = Start-Process -FilePath $exe -WorkingDirectory $Package -PassThru
        try {
            $deadline = [DateTime]::UtcNow.AddSeconds(40)
            do {
                Start-Sleep -Milliseconds 150
                $process.Refresh()
                if ($process.HasExited) {
                    throw "NORT exited before navigation with code $($process.ExitCode)"
                }
            } until ($process.MainWindowTitle -like '* | Example Domain' -or [DateTime]::UtcNow -ge $deadline)
            if ($process.MainWindowTitle -notlike '* | Example Domain') {
                throw 'NORT did not reach the expected HTTPS title'
            }
            $profiles = @(Get-ChildItem -LiteralPath $FixtureRoot -Directory -Filter 'nort-cef-*')
            if ($profiles.Count -ne 1) { throw 'Expected one owned profile during startup' }
            if (-not $process.CloseMainWindow() -or -not $process.WaitForExit(15000)) {
                throw 'NORT did not terminate after closing the window'
            }
            if ($process.ExitCode -ne 0) { throw "NORT exited with code $($process.ExitCode)" }
            $orphans = @(Get-CimInstance Win32_Process -Filter "name = 'nort-spike.exe'" |
                Where-Object ExecutablePath -EQ $exe)
            if ($orphans.Count) { throw 'NORT subprocesses remained after shutdown' }
            $cleanupDeadline = [DateTime]::UtcNow.AddSeconds(5)
            do {
                $remaining = @(Get-ChildItem -LiteralPath $FixtureRoot -Filter 'nort-cef-*')
                if ($remaining.Count) { Start-Sleep -Milliseconds 100 }
            } while ($remaining.Count -and [DateTime]::UtcNow -lt $cleanupDeadline)
            if ($remaining.Count) {
                $remaining | Where-Object Name -Like '*.diagnostic.txt' |
                    ForEach-Object { Get-Content -LiteralPath $_.FullName }
                throw 'NORT left a profile or diagnostic after normal shutdown'
            }
            Write-Host "Cycle $attempt passed HTTPS navigation, shutdown, and profile cleanup."
        }
        finally {
            $process.Refresh()
            if (-not $process.HasExited) { $null = $process.CloseMainWindow() }
            $process.Dispose()
        }
    }
}
finally {
    $env:TEMP = $oldTemp
    $env:TMP = $oldTmp
}
