param([Parameter(Mandatory)][string]$Distribution,[Parameter(Mandatory)][string]$Root,[string]$PreviousSetup,[string]$LocalFixtureManifest)
$ErrorActionPreference='Stop'
$localFixture=$null
if ($LocalFixtureManifest) {
    $localFixture=Get-Content -LiteralPath $LocalFixtureManifest -Raw | ConvertFrom-Json
    if ($localFixture.app_id -notmatch '^NORT\.Browser\.Fixture\.[a-f0-9]{32}$' -or
        [IO.Path]::GetFullPath($Root) -ne [IO.Path]::GetFullPath($localFixture.root) -or
        (Get-FileHash -LiteralPath (Join-Path $Distribution 'NORT-Setup-x64.exe')).Hash -ne $localFixture.setup_sha256 -or
        !$PreviousSetup -or (Get-FileHash -LiteralPath $PreviousSetup).Hash -ne $localFixture.previous_sha256) {
        throw 'Local distribution tests require the exact generated isolated installers.'
    }
}
if (($env:GITHUB_ACTIONS -ne 'true' -and !$localFixture) -or (Test-Path -LiteralPath $Root)) { throw 'A fresh CI or generated local fixture is required.' }
New-Item -ItemType Directory -Path $Root | Out-Null
$installed=Join-Path $Root 'installed'
$setup=Join-Path $Distribution 'NORT-Setup-x64.exe'
$flags=@('/CURRENTUSER','/VERYSILENT','/NORESTART',("/DIR=`"$installed`""))
function Run-Installer($File,$Arguments) {
    $p=Start-Process $File -ArgumentList $Arguments -Wait -PassThru -WindowStyle Hidden
    if ($p.ExitCode) { throw "Installer exit $($p.ExitCode)" }
}
if ($PreviousSetup) {
    $previousHash = (Get-FileHash -LiteralPath $PreviousSetup).Hash
    if (!$localFixture -and $previousHash -notin @('3614d8ebe1462e487a9933402c76cabab62dbae1f2f376e621345a014b03d901','46a5b039c21da4cd14c96c2a7e57cb18b2d826ccf9c4fb6b7b850047a1dcc4e0')) {
        throw 'Unexpected pinned previous installer checksum.'
    }
    Run-Installer $PreviousSetup $flags
} else {
    Run-Installer $setup $flags
}
$seedCycles=if ($PreviousSetup) { 1 } else { 2 }
& "$PSScriptRoot/smoke.ps1" -Persistent -Cycles $seedCycles -LegacyStartup:([bool]$PreviousSetup) -Package $installed -FixtureRoot "$Root/session"
$database="$Root/session/persistent/NORT Browser/browser.sqlite3"
$profileData=Split-Path -Parent $database
$preferences=Join-Path $profileData 'profiles.ini'
$secondary=Join-Path $profileData 'Profiles/8c96bb3a-806b-43da-a233-7c45ca74ae11'
New-Item -ItemType Directory -Path $secondary | Out-Null
Copy-Item -LiteralPath $database -Destination (Join-Path $secondary 'browser.sqlite3')
Set-Content -LiteralPath $preferences -Encoding Unicode -Value @'
[Startup]
Profile=default
[Names]
default=Upgrade fixture
8c96bb3a-806b-43da-a233-7c45ca74ae11=Separate fixture
[Language]
default=en
[Search]
default=1
'@
$preferenceHash=(Get-FileHash -LiteralPath $preferences).Hash
$secondaryHash=(Get-FileHash -LiteralPath (Join-Path $secondary 'browser.sqlite3')).Hash
$cookies=Join-Path $profileData 'Web/Default/Network/Cookies'
if (!(Test-Path -LiteralPath $cookies)) { throw 'Cookie fixture is missing.' }
$cookieHash=(Get-FileHash -LiteralPath $cookies).Hash
$hash=(Get-FileHash -LiteralPath $database).Hash
Run-Installer $setup $flags
if ((Get-FileHash -LiteralPath $database).Hash -ne $hash) { throw 'Upgrade modified the profile.' }
if ((Get-FileHash -LiteralPath $preferences).Hash -ne $preferenceHash -or
    (Get-FileHash -LiteralPath (Join-Path $secondary 'browser.sqlite3')).Hash -ne $secondaryHash -or
    (Get-FileHash -LiteralPath $cookies).Hash -ne $cookieHash) {
    throw 'Upgrade modified preferences, the separate profile, or Chromium cookies.'
}
if ($PreviousSetup) {
    $oldStorage = $env:NORT_TEST_STORAGE_ROOT
    try {
        $env:NORT_TEST_STORAGE_ROOT = "$Root/session/persistent"
        $app = Start-Process (Join-Path $installed 'NORT.exe') -WorkingDirectory $installed -PassThru
        $until = [datetime]::UtcNow.AddSeconds(35)
        do { Start-Sleep -Milliseconds 100; $app.Refresh() }
        until ($app.HasExited -or $app.MainWindowTitle -like '*NORT Home*' -or [datetime]::UtcNow -gt $until)
        if ($app.HasExited -or $app.MainWindowTitle -notlike '*NORT Home*') { throw 'Upgraded browser failed to restore Home.' }
        if (!$app.CloseMainWindow() -or !$app.WaitForExit(15000) -or $app.ExitCode) { throw 'Upgraded browser failed to exit cleanly.' }
        python "$PSScriptRoot/verify-upgrade.py" $database
        if ($LASTEXITCODE) { throw 'Upgraded database failed verification.' }
        if ((Get-FileHash -LiteralPath $preferences).Hash -ne $preferenceHash -or
            (Get-FileHash -LiteralPath (Join-Path $secondary 'browser.sqlite3')).Hash -ne $secondaryHash) {
            throw 'First upgraded launch changed saved preferences or another profile.'
        }
        $hash = (Get-FileHash -LiteralPath $database).Hash
    } finally { $env:NORT_TEST_STORAGE_ROOT = $oldStorage }
}
Run-Installer (Join-Path $installed 'unins000.exe') @('/VERYSILENT','/NORESTART')
if ((Test-Path "$installed/NORT.exe") -or (Get-FileHash -LiteralPath $database).Hash -ne $hash) { throw 'Uninstall integrity check failed.' }
if ((Get-FileHash -LiteralPath $preferences).Hash -ne $preferenceHash -or
    (Get-FileHash -LiteralPath (Join-Path $secondary 'browser.sqlite3')).Hash -ne $secondaryHash) {
    throw 'Uninstall modified persistent preferences or another profile.'
}
$portable=Join-Path $Root 'portable'
Expand-Archive -LiteralPath "$Distribution/NORT-Portable-x64.zip" -DestinationPath $portable
if (!(Test-Path "$portable/NORT.portable")) { throw 'Missing portable marker.' }
& "$PSScriptRoot/smoke.ps1" -Persistent -Package $portable -FixtureRoot "$Root/portable-session"
