param(
    [Parameter(Mandatory)][string] $Package,
    [Parameter(Mandatory)][string] $FixtureRoot
)
$ErrorActionPreference = 'Stop'
python "$PSScriptRoot/download_probe.py" "$Package" "$FixtureRoot"
if ($LASTEXITCODE -ne 0) { throw 'Download integration check failed.' }
