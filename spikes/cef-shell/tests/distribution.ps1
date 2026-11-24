param([Parameter(Mandatory)][string]$Distribution,[Parameter(Mandatory)][string]$Root)
$ErrorActionPreference='Stop'
if ($env:GITHUB_ACTIONS -ne 'true' -or (Test-Path -LiteralPath $Root)) { throw 'A fresh CI fixture is required.' }
New-Item -ItemType Directory -Path $Root | Out-Null
$installed=Join-Path $Root 'installed'
$setup=Join-Path $Distribution 'NORT-Setup-x64.exe'
$flags=@('/CURRENTUSER','/VERYSILENT','/NORESTART',("/DIR=`"$installed`""))
function Run-Installer($File,$Arguments) {
    $p=Start-Process $File -ArgumentList $Arguments -Wait -PassThru -WindowStyle Hidden
    if ($p.ExitCode) { throw "Installer exit $($p.ExitCode)" }
}
Run-Installer $setup $flags
& "$PSScriptRoot/smoke.ps1" -Persistent -Package $installed -FixtureRoot "$Root/session"
$database="$Root/session/persistent/NORT Browser/browser.sqlite3"
$hash=(Get-FileHash -LiteralPath $database).Hash
Run-Installer $setup $flags
if ((Get-FileHash -LiteralPath $database).Hash -ne $hash) { throw 'Upgrade modified the profile.' }
Run-Installer (Join-Path $installed 'unins000.exe') @('/VERYSILENT','/NORESTART')
if ((Test-Path "$installed/NORT.exe") -or (Get-FileHash -LiteralPath $database).Hash -ne $hash) { throw 'Uninstall integrity check failed.' }
$portable=Join-Path $Root 'portable'
Expand-Archive -LiteralPath "$Distribution/NORT-Portable-x64.zip" -DestinationPath $portable
if (!(Test-Path "$portable/NORT.portable")) { throw 'Missing portable marker.' }
& "$PSScriptRoot/smoke.ps1" -Persistent -Package $portable -FixtureRoot "$Root/portable-session"
