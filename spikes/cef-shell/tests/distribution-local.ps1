param(
    [Parameter(Mandatory)][string]$Package,
    [Parameter(Mandatory)][string]$Distribution,
    [Parameter(Mandatory)][string]$PreviousPackage,
    [Parameter(Mandatory)][string]$Root
)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
if (Test-Path -LiteralPath $Root) { throw 'Preserve existing evidence: choose a new fixture root.' }
$Package=(Resolve-Path -LiteralPath $Package).Path
$Distribution=(Resolve-Path -LiteralPath $Distribution).Path
$PreviousPackage=(Resolve-Path -LiteralPath $PreviousPackage).Path
foreach ($dir in $Package,$PreviousPackage) {
    if (!(Test-Path -LiteralPath (Join-Path $dir 'NORT.exe'))) { throw 'Missing fixture browser package.' }
}
$compiler=Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6/ISCC.exe'
if (!(Test-Path -LiteralPath $compiler)) { throw 'Inno Setup 6 is required.' }
New-Item -ItemType Directory -Path $Root | Out-Null
$Root=(Resolve-Path -LiteralPath $Root).Path
$appId='NORT.Browser.Fixture.'+[guid]::NewGuid().ToString('N')
$run=Join-Path $Root 'run'
$dist=New-Item -ItemType Directory -Path (Join-Path $Root 'distribution')
$old=New-Item -ItemType Directory -Path (Join-Path $Root 'previous')
$icon=(Resolve-Path -LiteralPath "$PSScriptRoot/../resources/nort.ico").Path

function Write-FixtureScript([string]$Text,[string]$Target) {
    if ($Text -notmatch '(?m)^AppId=NORT\.Browser\.Test\r?$') { throw 'Unexpected installer identity.' }
    $Text=$Text -replace '(?m)^AppId=NORT\.Browser\.Test\r?$',"AppId=$appId"
    $Text=$Text -replace '(?m)^CloseApplications=yes\r?$','CloseApplications=no'
    $Text=$Text -replace '(?m)^SetupIconFile=.*$',("SetupIconFile=`"$icon`"")
    # Keep real files/version/uninstall behavior, but remove every user-facing
    # shortcut, browser association and post-install launch/settings action.
    foreach ($section in 'Tasks','Icons','Registry','Run') {
        $Text=[regex]::Replace($Text,"(?ms)^\[$section\]\r?\n.*?(?=^\[|\z)",'')
    }
    if ($Text -match '(?m)^\[(Tasks|Icons|Registry|Run)\]') { throw 'Unsafe fixture side effects remain.' }
    [IO.File]::WriteAllText($Target,$Text,[Text.UTF8Encoding]::new($false))
}
$current=Get-Content -LiteralPath "$PSScriptRoot/../distribution/NORT.iss" -Raw
Write-FixtureScript $current (Join-Path $Root 'current.iss')
$previous=(& git -C "$PSScriptRoot/../../.." show '15cb039:spikes/cef-shell/distribution/NORT.iss') -join "`n"
if ($LASTEXITCODE) { throw 'Missing pinned previous installer source.' }
Write-FixtureScript $previous (Join-Path $Root 'previous.iss')
& $compiler /Qp "/DPackage=$Package" "/O$dist" (Join-Path $Root 'current.iss')
if ($LASTEXITCODE) { throw 'Current isolated installer compilation failed.' }
& $compiler /Qp "/DPackage=$PreviousPackage" "/O$old" (Join-Path $Root 'previous.iss')
if ($LASTEXITCODE) { throw 'Previous isolated installer compilation failed.' }
Copy-Item -LiteralPath (Join-Path $Distribution 'NORT-Portable-x64.zip') -Destination $dist
$setup=Join-Path $dist 'NORT-Setup-x64.exe'
$previousSetup=Join-Path $old 'NORT-Setup-x64.exe'
$manifest=Join-Path $Root 'fixture-manifest.json'
@{
    app_id=$appId;root=$run
    setup_sha256=(Get-FileHash -LiteralPath $setup).Hash
    previous_sha256=(Get-FileHash -LiteralPath $previousSetup).Hash
} | ConvertTo-Json | Set-Content -LiteralPath $manifest -Encoding utf8
& "$PSScriptRoot/distribution.ps1" -Distribution $dist -Root $run -PreviousSetup $previousSetup -LocalFixtureManifest $manifest
if ($LASTEXITCODE) { throw 'Local distribution verification failed.' }
Write-Host 'Isolated local install/0.12 upgrade/uninstall/portable checks passed; no owner shortcuts or browser registrations used.'
