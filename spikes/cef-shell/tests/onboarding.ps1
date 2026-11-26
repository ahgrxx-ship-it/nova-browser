param(
    [Parameter(Mandatory)][string] $Package,
    [Parameter(Mandatory)][string] $FixtureRoot
)

$ErrorActionPreference = 'Stop'
$packagePath = (Resolve-Path -LiteralPath $Package).Path
$exe = (Resolve-Path -LiteralPath (Join-Path $packagePath 'NORT.exe')).Path
if (-not [IO.Path]::IsPathRooted($FixtureRoot) -or (Test-Path -LiteralPath $FixtureRoot)) {
    throw 'FixtureRoot must be a new absolute directory.'
}
$fixture = (New-Item -ItemType Directory -Path $FixtureRoot).FullName

if (-not ('NortOnboardingUi' -as [type])) {
Add-Type @"
using System;
using System.Runtime.InteropServices;

public static class NortOnboardingUi {
    delegate bool Visitor(IntPtr hwnd, IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumWindows(Visitor visit, IntPtr data);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out int pid);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr hwnd, int id);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr hwnd, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr hwnd, uint msg,
        IntPtr w, IntPtr l, uint flags, uint timeout, out UIntPtr value);

    public static IntPtr Find(int process, int childId) {
        IntPtr match = IntPtr.Zero;
        EnumWindows(delegate(IntPtr hwnd, IntPtr data) {
            int id; GetWindowThreadProcessId(hwnd, out id);
            if (process != id || !IsWindowVisible(hwnd) || GetDlgItem(hwnd,childId)==IntPtr.Zero) return true;
            match=hwnd; return false;
        },IntPtr.Zero);
        return match;
    }

    public static long Send(IntPtr hwnd, uint message, int w, IntPtr l) {
        UIntPtr result;
        if (SendMessageTimeoutW(hwnd,message,(IntPtr)w,l,2,2000,out result)==IntPtr.Zero)
            throw new Exception("Native control timed out.");
        return unchecked((long)result.ToUInt64());
    }
}
"@
}

function Wait-Ui([scriptblock] $Condition, [string] $Description) {
    $deadline = [DateTime]::UtcNow.AddSeconds(30)
    do {
        if ($process.HasExited) { throw "NORT exited with $($process.ExitCode) during $Description." }
        $value = & $Condition
        if ($value) { return $value }
        Start-Sleep -Milliseconds 80
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Timed out waiting for $Description."
}
function Find-Panel([int] $ChildId) {
    Wait-Ui { $window = [NortOnboardingUi]::Find($process.Id,$ChildId); if ($window -ne [IntPtr]::Zero) { $window } } "panel containing $ChildId"
}
function Child([IntPtr] $Panel,[int] $Id) {
    $control = [NortOnboardingUi]::GetDlgItem($Panel,$Id)
    if ($control -eq [IntPtr]::Zero) { throw "Missing child control $Id" }
    return $control
}
function Wait-Page([IntPtr] $Panel,[int] $Id) {
    $null = Wait-Ui { [NortOnboardingUi]::IsWindowVisible((Child $Panel $Id)) } "visible wizard control $Id"
}
function Click([IntPtr] $Panel,[int] $Id) {
    $control = Child $Panel $Id
    if (-not [NortOnboardingUi]::IsWindowVisible($control) -or
        -not [NortOnboardingUi]::PostMessageW($Panel,0x111,[IntPtr]$Id,$control)) {
        throw "Could not invoke visible button $Id"
    }
}
function Select-Row([IntPtr] $Panel,[int] $Id,[int] $Index) {
    $control = Child $Panel $Id
    if ([NortOnboardingUi]::Send($control,0x186,$Index,[IntPtr]::Zero) -ne $Index) {
        throw "Could not select row $Index in list $Id"
    }
    $null = [NortOnboardingUi]::Send($Panel,0x111,(65536 + $Id),$control)
}
function Assert-Row([IntPtr] $Panel,[int] $Id,[int] $Expected) {
    if ([NortOnboardingUi]::Send((Child $Panel $Id),0x188,0,[IntPtr]::Zero) -ne $Expected) {
        throw "List $Id did not retain row $Expected"
    }
}

$start = [Diagnostics.ProcessStartInfo]::new()
$start.FileName = $exe
$start.WorkingDirectory = $packagePath
$start.UseShellExecute = $false
$start.EnvironmentVariables['TEMP'] = $fixture
$start.EnvironmentVariables['TMP'] = $fixture
$start.EnvironmentVariables['NORT_TEST_STORAGE_ROOT'] = Join-Path $fixture 'persistent'
$start.EnvironmentVariables['NORT_TEST_TEMPORARY_CEF'] = '1'
$start.EnvironmentVariables['NORT_TEST_WELCOME'] = '1'
foreach ($cycle in 1..2) {
    $process = [Diagnostics.Process]::Start($start)
    try {
        if ($cycle -eq 1) {
            $welcome = Find-Panel 141
            Wait-Page $welcome 143
            Click $welcome 1
            Wait-Page $welcome 151
            Click $welcome 153
            Wait-Page $welcome 143
            Click $welcome 1
            Wait-Page $welcome 151
            Click $welcome 1
            Wait-Page $welcome 146
            Select-Row $welcome 146 1 # Spanish
            Select-Row $welcome 148 1 # Google
            Select-Row $welcome 150 1 # Home on startup
            Click $welcome 1
            Wait-Page $welcome 152
            Click $welcome 1
        }
        $browser = Find-Panel 110
        $null = Wait-Ui { [NortOnboardingUi]::IsWindowEnabled((Child $browser 110)) } 'loaded startup preferences'
        Click $browser 110
        $settings = Find-Panel 161
        Assert-Row $settings 162 1 # Home on startup
        Select-Row $settings 161 1
        Assert-Row $settings 162 1 # Google
        Select-Row $settings 161 4
        Assert-Row $settings 162 1 # Spanish
        Click $settings 2
        $null = Wait-Ui { -not [NortOnboardingUi]::IsWindowVisible($settings) } 'settings to close'
        if (-not [NortOnboardingUi]::PostMessageW($browser,0x10,[IntPtr]::Zero,[IntPtr]::Zero) -or
            -not $process.WaitForExit(15000) -or $process.ExitCode -ne 0) {
            throw "NORT failed normal shutdown in cycle $cycle."
        }
        # The verified cleaner can outlive the browser after a transient sharing violation.
        $cleanupTimer = [Diagnostics.Stopwatch]::StartNew()
        do {
            $remaining = @(Get-ChildItem -LiteralPath $fixture -Filter 'nort-cef-*')
            if (-not $remaining.Count -or $cleanupTimer.Elapsed.TotalSeconds -ge 5) { break }
            Start-Sleep -Milliseconds 100
        } while ($true)
        if ($remaining.Count) {
            $remaining | Where-Object Name -Like '*.diagnostic.txt' |
                ForEach-Object { Get-Content -LiteralPath $_.FullName }
            throw "Temporary profile or diagnostic still present five seconds after cycle ${cycle}: $($remaining.Name -join ', ')"
        }
    } finally {
        if (-not $process.HasExited) {
            # Close only this fixture process and its owned dialogs.
            foreach ($childId in 161,141,110) {
                $panel = [NortOnboardingUi]::Find($process.Id,$childId)
                if ($panel -ne [IntPtr]::Zero) {
                    $null = [NortOnboardingUi]::PostMessageW($panel,0x10,[IntPtr]::Zero,[IntPtr]::Zero)
                }
            }
            if (-not $process.WaitForExit(5000)) { $process.Kill(); $process.WaitForExit(5000) | Out-Null }
        }
        $process.Dispose()
    }
}
Write-Host 'Onboarding passed: four pages, backward navigation, settings button, language/search/startup persistence, normal shutdown and temporary profile cleanup.'
