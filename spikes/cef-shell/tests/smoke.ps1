param(
    [Parameter(Mandatory)]
    [string] $Package,
    [Parameter(Mandatory)]
    [string] $FixtureRoot,
    [switch] $Persistent,
    [switch] $Connected,
    [switch] $Redirects,
    [switch] $CrossOriginRedirects,
    [switch] $VerifyZoom,
    [switch] $VerifyHorizon,
    [ValidateRange(1,2)][int] $Cycles = 2,
    [switch] $LegacyStartup
)

$ErrorActionPreference = 'Stop'
if (-not ("NortTabSmoke" -as [type])) {
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class NortTabSmoke {
    delegate bool Visitor(IntPtr hwnd, IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumWindows(Visitor visitor, IntPtr data);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out int process);
    [DllImport("user32.dll", CharSet=CharSet.Unicode, ExactSpelling=true)] static extern int GetWindowTextW(IntPtr hwnd, StringBuilder value, int size);
    public static IntPtr FindShell(int process) { return FindOwnedClass(process,"NortCefPrototype"); }
    public static IntPtr FindOwnedClass(int process, string className) {
        IntPtr found=IntPtr.Zero;
        EnumWindows(delegate(IntPtr hwnd, IntPtr data) {
            int owner; GetWindowThreadProcessId(hwnd,out owner);
            var name=new StringBuilder(100);
            GetClassNameW(hwnd,name,100);
            if (owner==process && name.ToString()==className) { found=hwnd; return false; }
            return true;
        },IntPtr.Zero);
        return found;
    }
    public static string ShellTitle(IntPtr hwnd) {
        var title=new StringBuilder(256); GetWindowTextW(hwnd,title,256); return title.ToString();
    }
    [DllImport("user32.dll", CharSet=CharSet.Unicode, ExactSpelling=true)]
    public static extern IntPtr GetPropW(IntPtr hwnd, string name);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr hwnd);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr hwnd, StringBuilder value, int size);
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint access,bool inherit,int id);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr handle);
    [DllImport("advapi32.dll")] static extern bool OpenProcessToken(IntPtr process,uint access,out IntPtr token);
    [DllImport("advapi32.dll")] static extern bool GetTokenInformation(IntPtr token,int kind,out int value,int size,out int length);
    public static bool IsAppContainer(int id) {
        var process=OpenProcess(0x1000,false,id);
        if(process==IntPtr.Zero) return false;
        try {
            IntPtr token;
            if (!OpenProcessToken(process,8,out token)) return false;
            try {
                int value,length;
                return GetTokenInformation(token,29,out value,4,out length) && value!=0;
            } finally { CloseHandle(token); }
        } finally { CloseHandle(process); }
    }
    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll", ExactSpelling=true)]
    public static extern IntPtr GetClassLongPtrW(IntPtr window, int index);
    [DllImport("user32.dll", SetLastError=true)]
    public static extern bool PostMessageW(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);
    [DllImport("user32.dll", CharSet=CharSet.Unicode, ExactSpelling=true, SetLastError=true)]
    public static extern IntPtr SendMessageTimeoutW(IntPtr hwnd, uint msg, IntPtr wparam,
        string lparam, uint flags, uint timeout, out UIntPtr result);
    [DllImport("user32.dll", CharSet=CharSet.Unicode, ExactSpelling=true, SetLastError=true)]
    public static extern IntPtr SendMessageTimeoutW(IntPtr hwnd, uint msg, IntPtr wparam,
        StringBuilder lparam, uint flags, uint timeout, out UIntPtr result);
    [DllImport("user32.dll", SetLastError=true)]
    public static extern IntPtr SendMessageTimeoutW(IntPtr hwnd, uint msg, IntPtr wparam,
        IntPtr lparam, uint flags, uint timeout, out UIntPtr result);
}
"@
}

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

function Wait-ButtonLabel([IntPtr] $Button, [string] $Label) {
    $deadline = [DateTime]::UtcNow.AddSeconds(8)
    do {
        $buffer = [System.Text.StringBuilder]::new(80)
        $result = [UIntPtr]::Zero
        $sent = [NortTabSmoke]::SendMessageTimeoutW($Button, 0x000D, [IntPtr]80,
            $buffer, 2, 500, [ref]$result)
        if ($sent -ne [IntPtr]::Zero -and $buffer.ToString() -eq $Label) { return }
        Start-Sleep -Milliseconds 75
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Favorite button did not show '$Label'"
}

function Wait-WindowTitle([System.Diagnostics.Process] $Process, [string] $Title) {
    $deadline = [DateTime]::UtcNow.AddSeconds(40)
    do {
        $Process.Refresh()
        if ($Process.HasExited) { throw "NORT exited with code $($Process.ExitCode)" }
        $shell=[NortTabSmoke]::FindShell($Process.Id)
        if ([NortTabSmoke]::ShellTitle($shell) -eq "NORT Browser | $Title") { return }
        Start-Sleep -Milliseconds 150
    } while ([DateTime]::UtcNow -lt $deadline)
    $observed = switch -Exact ($Process.MainWindowTitle) {
        'NORT Browser | NORT Home' { 'Home' }
        'NORT Browser | Fixture fresh' { 'fixture fresh' }
        'NORT Browser | Fixture retained' { 'fixture retained' }
        'NORT Browser | Checking profile' { 'fixture loading' }
        'NORT Browser | Example Domain' { 'example' }
        default { 'other' }
    }
    $read = [Text.StringBuilder]::new(256)
    $diagnostic = [NortTabSmoke]::GetPropW($Process.MainWindowHandle,'NORT.TestNavigation').ToInt64()
    if ($diagnostic -gt 0) {
        $flags = $diagnostic - 1
        $stage = switch ($flags -band 255) {
            1 {'no browser'} 2 {'entered'} 3 {'invalid input'} 4 {'invalid scheme'}
            5 {'queued for Home'} 6 {'LoadURL issued'} 7 {'Home queue drained'} default {'unknown'}
        }
        Write-Host "Navigation stage: $stage; Home ready: $(!!($flags -band 256)); frame valid: $(!!($flags -band 512))."
    }
    $outcome = [UIntPtr]::Zero
    $control = [NortTabSmoke]::GetDlgItem($Process.MainWindowHandle,103)
    if ($control -ne [IntPtr]::Zero) {
        $null = [NortTabSmoke]::SendMessageTimeoutW($control,0x000D,[IntPtr]256,$read,2,1000,[ref]$outcome)
        $kind=if (!$read.Length) {'empty'} elseif ($read.ToString() -eq $script:fixtureTarget) {'fixture'} elseif ($read.ToString() -eq 'https://example.com/') {'example'} else {'other'}
        Write-Host "Diagnostic address class: $kind (no URL recorded)."
    }
    if ($script:probeJournal -and (Test-Path -LiteralPath $script:probeJournal)) {
        Write-Host 'Synthetic request journal (booleans only):'
        Get-Content -LiteralPath $script:probeJournal -Tail 6 | Write-Host
    }
    throw "Expected '$Title', observed $observed."
}

$Package = (Resolve-Path -LiteralPath $Package).Path
$exe = Join-Path $Package 'NORT.exe'
$oldTemporary = $env:NORT_TEST_TEMPORARY_CEF
$env:NORT_TEST_TEMPORARY_CEF = if ($Persistent) { "0" } else { "1" }
$oldTemp = $env:TEMP
$oldTmp = $env:TMP
$oldStorage = $env:NORT_TEST_STORAGE_ROOT
$oldConnected = $env:NORT_CONNECTED
if ($Connected) { $env:NORT_CONNECTED = '1' } else { $env:NORT_CONNECTED = $null }
New-Item -ItemType Directory -Path $FixtureRoot | Out-Null
$FixtureRoot = (Resolve-Path -LiteralPath $FixtureRoot).Path
$env:TEMP = $env:TMP = $FixtureRoot
$env:NORT_TEST_STORAGE_ROOT = Join-Path $FixtureRoot 'persistent'
$profileName = if ($Connected) { 'NORT Connected' } else { 'NORT Browser' }
$engineName = if ($Connected) { 'WebConnected' } else { 'Web' }
$database = Join-Path $env:NORT_TEST_STORAGE_ROOT "$profileName/browser.sqlite3"
$profileRoot = Split-Path -Parent $database
New-Item -ItemType Directory -Path $profileRoot -Force | Out-Null
Set-Content -LiteralPath (Join-Path $profileRoot 'profiles.ini') -Encoding Unicode -Value "[Language]`r`ndefault=en"
$probe=$null
try {
    if ($Persistent) {
        $portFile=Join-Path $FixtureRoot 'probe.port'
        $script:probeJournal=Join-Path $FixtureRoot 'probe-requests.jsonl'
        $script:fixtureTarget=$null
        $probe=Start-Process python -ArgumentList @('-u',("`"$PSScriptRoot/profile-probe.py`""),'--journal',("`"$script:probeJournal`"")) -WindowStyle Hidden -RedirectStandardOutput $portFile -PassThru
        $until=[datetime]::UtcNow.AddSeconds(8)
        do { Start-Sleep -Milliseconds 100; $port=Get-Content -LiteralPath $portFile -ErrorAction SilentlyContinue } until ($port -or [datetime]::UtcNow -gt $until)
        if (!$port) { throw 'Loopback fixture did not start.' }
    }
    foreach ($attempt in 1..$Cycles) {
        # The legacy release supports URL launch. Use it for the old-version seed
        # instead of injecting a navigation while its initial Home is loading.
        $launch = @{}
        if ($LegacyStartup -and $Persistent) { $launch.ArgumentList = "http://127.0.0.1:$port/" }
        $process = Start-Process -FilePath $exe -WorkingDirectory $Package -PassThru @launch
        try {
            if ($LegacyStartup -and $Persistent) { Wait-WindowTitle $process 'Fixture fresh' }
            else { Wait-WindowTitle $process 'NORT Home' }
            $window = [NortTabSmoke]::FindShell($process.Id)
            if ([NortTabSmoke]::GetClassLongPtrW($window, -14) -eq [IntPtr]::Zero -or
                [NortTabSmoke]::GetClassLongPtrW($window, -34) -eq [IntPtr]::Zero) {
                throw 'The window is missing its large or small icon'
            }
            $strip = [NortTabSmoke]::GetDlgItem($window, 105)
            $plus = [NortTabSmoke]::GetDlgItem($window, 106)
            if ($strip -eq [IntPtr]::Zero -or $plus -eq [IntPtr]::Zero) {
                throw 'Missing native tab controls'
            }
            $initialTabs = if ($attempt -eq 1) { 1 } else { 3 }
            Wait-TabCount $strip $initialTabs
            # The immutable 0.9 release has no loading-state accessibility label.
            if ($LegacyStartup) { Start-Sleep -Milliseconds 500 }
            $readyDeadline = [datetime]::UtcNow.AddSeconds(15)
            $settings = [NortTabSmoke]::GetDlgItem($window,110)
            while ($settings -ne [IntPtr]::Zero -and -not [NortTabSmoke]::IsWindowEnabled($settings)) {
                if ([datetime]::UtcNow -gt $readyDeadline) { throw 'Startup session did not become ready.' }
                Start-Sleep -Milliseconds 75
            }
            $address = [NortTabSmoke]::GetDlgItem($window, 103)
            $go = [NortTabSmoke]::GetDlgItem($window, 104)
            $result = [UIntPtr]::Zero
            if ($Persistent) {
                $target="http://127.0.0.1:$port/"
                if ($CrossOriginRedirects) { $target += 'cross-origin-redirect' }
                elseif ($Redirects) { $target += 'redirect' }
                $script:fixtureTarget=$target
                if ($go -eq [IntPtr]::Zero -or $address -eq [IntPtr]::Zero) { throw 'Missing navigation controls for loopback fixture.' }
                if (!$LegacyStartup) { Wait-WindowTitle $process 'NORT Home' }
                Wait-ButtonLabel ([NortTabSmoke]::GetDlgItem($window,102)) 'Reload'
                if (!$LegacyStartup) {
                $sent = [NortTabSmoke]::SendMessageTimeoutW($address,0x000C,[IntPtr]::Zero,$target,2,1000,[ref]$result)
                if ($sent -eq [IntPtr]::Zero -or $result -eq [UIntPtr]::Zero) { throw "Loopback URL edit failed in cycle $attempt." }
                $readback = [Text.StringBuilder]::new(256)
                $sent = [NortTabSmoke]::SendMessageTimeoutW($address,0x000D,[IntPtr]256,$readback,2,1000,[ref]$result)
                if ($sent -eq [IntPtr]::Zero -or $readback.ToString() -cne $target) { throw "Loopback URL did not remain in the address bar in cycle $attempt." }
                # Use the same queued native command as the public HTTPS check.
                # Keep CEF navigation on the application's normal message-loop turn,
                # rather than inside a cross-process synchronous SendMessage call.
                if (-not [NortTabSmoke]::PostMessageW($window,0x0111,[IntPtr]104,$go)) {
                    throw "Loopback navigation command could not be queued in cycle $attempt."
                }
                }
                $expected=if ($attempt -eq 1) { 'Fixture fresh' } else { 'Fixture retained' }
                Wait-WindowTitle $process $expected
            }
            if ($address -eq [IntPtr]::Zero -or $go -eq [IntPtr]::Zero -or
                [NortTabSmoke]::SendMessageTimeoutW($address, 0x000C, [IntPtr]::Zero,
                    'https://example.com/', 2, 1000, [ref]$result) -eq [IntPtr]::Zero -or
                -not [NortTabSmoke]::PostMessageW($window, 0x0111, [IntPtr]104, $go)) {
                throw 'Could not submit a public HTTPS URL through the native address bar'
            }
            Wait-WindowTitle $process 'Example Domain'
            if ($VerifyHorizon) {
                $null=[NortTabSmoke]::PostMessageW($window,0x8001,[IntPtr]11,[IntPtr]::Zero)
                $deadline=[DateTime]::UtcNow.AddSeconds(5)
                do {
                    $find=[NortTabSmoke]::FindOwnedClass($process.Id,'NortFindBar')
                    if ($find -ne [IntPtr]::Zero) { break }
                    Start-Sleep -Milliseconds 50
                } while ([DateTime]::UtcNow -lt $deadline)
                if ($find -eq [IntPtr]::Zero) { throw 'Native find bar did not open.' }
                $edit=[NortTabSmoke]::GetDlgItem($find,0)
                $result=[UIntPtr]::Zero
                $sent=[NortTabSmoke]::SendMessageTimeoutW($edit,0x000C,[IntPtr]::Zero,'Example',2,1000,[ref]$result)
                if ($sent -eq [IntPtr]::Zero) { throw 'Could not enter the synthetic find query.' }
                $next=[NortTabSmoke]::GetDlgItem($find,2)
                $null=[NortTabSmoke]::PostMessageW($find,0x0111,[IntPtr]2,$next)
                $deadline=[DateTime]::UtcNow.AddSeconds(5)
                do {
                    $matches=[NortTabSmoke]::GetPropW($window,'NORT.TestFindCount').ToInt64()
                    if ($matches -gt 1) { break }
                    Start-Sleep -Milliseconds 50
                } while ([DateTime]::UtcNow -lt $deadline)
                if ($matches -le 1) { throw 'CEF did not report a match for the synthetic query.' }
                $null=[NortTabSmoke]::PostMessageW($find,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)
                Write-Host 'Native find bar and real CEF match callback passed.'
            }
            if ($VerifyZoom) {
                foreach ($command in 6,7,6,8) {
                    if (-not [NortTabSmoke]::PostMessageW($window,0x8001,[IntPtr]$command,[IntPtr]::Zero)) {
                        throw 'Zoom command could not be queued.'
                    }
                    $deadline=[DateTime]::UtcNow.AddSeconds(5)
                    do {
                        $percent=[NortTabSmoke]::GetPropW($window,'NORT.TestZoomPercent').ToInt64()
                        $correct=if ($command -eq 6) { $percent -gt 100 } else { $percent -eq 100 }
                        if ($correct) { break }
                        Start-Sleep -Milliseconds 50
                    } while ([DateTime]::UtcNow -lt $deadline)
                    if (!$correct) { throw "CEF zoom command $command did not update its real level (observed $percent)." }
                }
                Write-Host 'Official CEF zoom in/out/reset passed.'
            }
            $network=@(Get-CimInstance Win32_Process -Filter "Name='NORT.exe'" |
                Where-Object { $_.ExecutablePath -eq $exe -and $_.CommandLine -match 'network\.mojom\.NetworkService' })
            if ($network.Count -ne 1 -or $network[0].CommandLine -notmatch '--service-sandbox-type=network\b' -or
                ![NortTabSmoke]::IsAppContainer($network[0].ProcessId)) {
                throw 'Network service did not demonstrate AppContainer isolation after HTTPS navigation.'
            }
            $favorite = [NortTabSmoke]::GetDlgItem($window, 107)
            if ($favorite -eq [IntPtr]::Zero) { throw 'Missing favorite button' }
            if ($attempt -eq 1) {
                Wait-ButtonLabel $favorite 'Add favorite'
                if (-not [NortTabSmoke]::PostMessageW($window, 0x0111, [IntPtr]107, $favorite)) {
                    throw 'Could not invoke the favorite button'
                }
            }
            Wait-ButtonLabel $favorite 'Remove favorite'
            foreach ($count in ($initialTabs + 1)..($initialTabs + 2)) {
                if (-not [NortTabSmoke]::PostMessageW($window, 0x0111, [IntPtr]106, $plus)) {
                    throw 'Could not invoke the new-tab button'
                }
                Wait-TabCount $strip $count
                Wait-WindowTitle $process 'NORT Home'
            }
            if (-not [NortTabSmoke]::PostMessageW($window, 0x8001, [IntPtr]1, [IntPtr]::Zero)) {
                throw 'Could not invoke the close-tab command'
            }
            Wait-TabCount $strip ($initialTabs + 1)
            if ($VerifyHorizon) {
                $null=[NortTabSmoke]::PostMessageW($window,0x8001,[IntPtr]9,[IntPtr]::Zero)
                Wait-TabCount $strip ($initialTabs + 2)
                $null=[NortTabSmoke]::PostMessageW($window,0x8001,[IntPtr]1,[IntPtr]::Zero)
                Wait-TabCount $strip ($initialTabs + 1)
                Write-Host 'Closed tab reopened and closed through the shared native route.'
            }
            if (-not [NortTabSmoke]::PostMessageW($window, 0x0111, [IntPtr]106, $plus)) {
                throw 'Could not reopen a third tab'
            }
            Wait-TabCount $strip ($initialTabs + 2)
            $profiles = @(Get-ChildItem -LiteralPath $FixtureRoot -Directory -Filter 'nort-cef-*')
            $expectedTemporary = if ($Persistent) { 0 } else { 1 }
            if ($profiles.Count -ne $expectedTemporary) { throw 'Unexpected temporary profile count' }
            if ($Persistent -and !(Test-Path "$env:NORT_TEST_STORAGE_ROOT/$profileName/$engineName/Default")) {
                throw 'Missing persistent Chromium profile'
            }
            if (-not [NortTabSmoke]::PostMessageW($window,0x0010,[IntPtr]::Zero,[IntPtr]::Zero) -or -not $process.WaitForExit(15000)) {
                throw 'NORT did not terminate after closing the window'
            }
            if ($process.ExitCode -ne 0) { throw "NORT exited with code $($process.ExitCode)" }
            $drain = [Diagnostics.Stopwatch]::StartNew()
            do {
                $orphans = @(Get-CimInstance Win32_Process -Filter "name = 'NORT.exe'" |
                    Where-Object ExecutablePath -EQ $exe)
                if ($orphans.Count) { Start-Sleep -Milliseconds 100 }
            } while ($orphans.Count -and $drain.Elapsed.TotalSeconds -lt 5)
            if ($orphans.Count) { throw "$($orphans.Count) NORT processes still running five seconds after shutdown" }
            Write-Host "Process drain confirmed after $($drain.ElapsedMilliseconds) ms."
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
            if (-not (Test-Path -LiteralPath $database -PathType Leaf)) {
                throw 'Temporary profile cleanup removed the persistent database'
            }
            Write-Host "Cycle $attempt passed HTTPS, favorite persistence, session restore, tabs, shutdown, and profile cleanup."
        }
        finally {
            $process.Refresh()
            if (-not $process.HasExited) {
                $ownedShell=[NortTabSmoke]::FindShell($process.Id)
                if ($ownedShell -ne [IntPtr]::Zero) {
                    $null=[NortTabSmoke]::PostMessageW($ownedShell,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)
                }
            }
            $process.Dispose()
        }
    }
}
finally {
    if ($probe -and !$probe.HasExited) { $probe.Kill(); $probe.WaitForExit() }
    $env:NORT_TEST_TEMPORARY_CEF = $oldTemporary
    $env:TEMP = $oldTemp
    $env:TMP = $oldTmp
    $env:NORT_TEST_STORAGE_ROOT = $oldStorage
    $env:NORT_CONNECTED = $oldConnected
}
