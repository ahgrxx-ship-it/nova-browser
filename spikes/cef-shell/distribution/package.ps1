param([Parameter(Mandatory)][string]$Package,[Parameter(Mandatory)][string]$Output)
$ErrorActionPreference='Stop'
$Package=(Resolve-Path -LiteralPath $Package).Path
if (Test-Path -LiteralPath $Output) { throw 'Choose a new output directory.' }
New-Item -ItemType Directory -Path $Output | Out-Null
$Output=(Resolve-Path -LiteralPath $Output).Path
$compiler=Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6/ISCC.exe'
if (!(Test-Path -LiteralPath $compiler)) { throw 'Inno Setup 6 is required on the packaging runner.' }
foreach ($name in 'NORT.exe','NORT.dll','libcef.dll','CEF-LICENSE.txt','CEF-CREDITS.html') {
    if (!(Test-Path -LiteralPath (Join-Path $Package $name))) { throw "Missing package component $name" }
}
$metadata = cargo metadata --locked --filter-platform x86_64-pc-windows-msvc --format-version 1 --manifest-path "$PSScriptRoot/../policy/Cargo.toml" | ConvertFrom-Json
if ($LASTEXITCODE) { throw 'Could not identify Rust dependency licenses.' }
$notices=New-Item -ItemType Directory -Path "$Package/Rust-licenses" -Force
foreach ($crate in $metadata.packages | Where-Object source -Like 'registry+*') {
    $key="$($crate.name)-$($crate.version)"
    $dir=New-Item -ItemType Directory -Path (Join-Path $notices $key) -Force
    $crate.license | Set-Content -LiteralPath (Join-Path $dir 'SPDX.txt')
    Get-ChildItem (Split-Path $crate.manifest_path) -File | Where-Object Name -Match '^(LICENSE|COPYING|NOTICE)' |
        Copy-Item -Destination $dir
}
& $compiler /Qp "/DPackage=$Package" "/O$Output" "$PSScriptRoot/NORT.iss"
if ($LASTEXITCODE) { throw 'Installer compilation failed.' }
Copy-Item -LiteralPath "$PSScriptRoot/README.txt" -Destination $Output
$zip=Join-Path $Output 'NORT-Portable-x64.zip'
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::CreateFromDirectory($Package,$zip,[IO.Compression.CompressionLevel]::Fastest,$false)
$archive=[IO.Compression.ZipFile]::Open($zip,[IO.Compression.ZipArchiveMode]::Update)
try { $null=$archive.CreateEntry('NORT.portable') } finally { $archive.Dispose() }
Get-FileHash "$Output/NORT-*" -Algorithm SHA256 | ForEach-Object {
    "$($_.Hash.ToLowerInvariant())  $([IO.Path]::GetFileName($_.Path))"
} | Set-Content -LiteralPath "$Output/SHA256SUMS.txt" -Encoding ascii
