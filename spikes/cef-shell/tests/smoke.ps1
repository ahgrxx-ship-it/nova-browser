param(
    [Parameter(Mandatory)]
    [string] $Package,
    [Parameter(Mandatory)]
    [string] $FixtureRoot
)

$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class NortTabSmoke {
    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll", ExactSpelling=true)]
    public static extern IntPtr GetClassLongPtrW(IntPtr window, int index);
    [DllImport("user32.dll", SetLastError=true)]
    public static extern bool PostMessageW(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);
    [DllImport("user32.dll", CharSet=CharSet.Unicode, ExactSpelling=true, SetLastError=true)]
    public static extern IntPtr SendMessageTimeoutW(IntPtr hwnd, uint msg, IntPtr wparam,
        string lparam, uint flags, uint timeout, out UIntPtr result);
    [DllImport("user32.dll", SetLastError=true)]
    public static extern IntPtr SendMessageTimeoutW(IntPtr hwnd, uint msg, IntPtr wparam,
        IntPtr lparam, uint flags, uint timeout, out UIntPtr result);
}
"@

function Wait-TabCount([IntPtr] $Strip, [int] $Expected) {
    $deadline = [DateTime]::UtcNow.AddSeconds(8)
    do {
        $count = [UIntPtr]::Zero
        $sent = [NortTabSmoke]::SendMessageTimeoutW($Strip, 0x1304, [IntPtr]::Zero, [IntPtr]::Zero, 2, 500, [ref]$count)
        if ($sent -ne [IntPtr]::Zero -and $count.ToUInt64() -eq $Expected) { return }
        Start-Sleep -Milliseconds 75
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Tab count did not reach $Expected"
}

function Wait-WindowTitle([System.Diagnostics.Process] $Process, [string] $Title) {
    $deadline = [DateTime]::UtcNow.AddSeconds(40)
    do {
        $Process.Refresh()
        if ($Process.HasExited) { throw "NORT exited with code $($Process.ExitCode)" }
        if ($Process.MainWindowTitle -eq "NORT Browser | $Title") { return }
        Start-Sleep -Milliseconds 150
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Expected '$Title', saw '$($Process.MainWindowTitle)'"
}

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
            Wait-WindowTitle $process 'NORT Home'
            $window = $process.MainWindowHandle
            if ([NortTabSmoke]::GetClassLongPtrW($window, -14) -eq [IntPtr]::Zero -or
                [NortTabSmoke]::GetClassLongPtrW($window, -34) -eq [IntPtr]::Zero) {
                throw 'The window is missing its large or small icon'
            }
            $strip = [NortTabSmoke]::GetDlgItem($window, 105)
            $plus = [NortTabSmoke]::GetDlgItem($window, 106)
            if ($strip -eq [IntPtr]::Zero -or $plus -eq [IntPtr]::Zero) {
                throw 'Missing native tab controls'
            }
            Wait-TabCount $strip 1
            $address = [NortTabSmoke]::GetDlgItem($window, 103)
            $go = [NortTabSmoke]::GetDlgItem($window, 104)
            $result = [UIntPtr]::Zero
            if ($address -eq [IntPtr]::Zero -or $go -eq [IntPtr]::Zero -or
                [NortTabSmoke]::SendMessageTimeoutW($address, 0x000C, [IntPtr]::Zero,
                    'https://example.com/', 2, 1000, [ref]$result) -eq [IntPtr]::Zero -or
                -not [NortTabSmoke]::PostMessageW($window, 0x0111, [IntPtr]104, $go)) {
                throw 'Could not submit a public HTTPS URL through the native address bar'
            }
            Wait-WindowTitle $process 'Example Domain'
            foreach ($count in 2..3) {
                if (-not [NortTabSmoke]::PostMessageW($window, 0x0111, [IntPtr]106, $plus)) {
                    throw 'Could not invoke the new-tab button'
                }
                Wait-TabCount $strip $count
                Wait-WindowTitle $process 'NORT Home'
            }
            if (-not [NortTabSmoke]::PostMessageW($window, 0x8001, [IntPtr]1, [IntPtr]::Zero)) {
                throw 'Could not invoke the close-tab command'
            }
            Wait-TabCount $strip 2
            if (-not [NortTabSmoke]::PostMessageW($window, 0x0111, [IntPtr]106, $plus)) {
                throw 'Could not reopen a third tab'
            }
            Wait-TabCount $strip 3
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
            Write-Host "Cycle $attempt passed local home, HTTPS, three-tab creation, tab close, window shutdown, and profile cleanup."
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
