param(
    [Parameter(Mandatory)]
    [string] $BuildRoot
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
New-Item -ItemType Directory -Force -Path $BuildRoot | Out-Null
$BuildRoot = (Resolve-Path -LiteralPath $BuildRoot).Path
$cef = 'cef_binary_156.0.30+g6028375+chromium-156.0.8078.96_windows64_minimal'
$archive = Join-Path $BuildRoot "$cef.tar.bz2"
$cefRoot = Join-Path $BuildRoot $cef
$sha256 = '74FD321975E99703ACD8FC7E3C1B0859292F61B388F4052A0CD7EF1FB3B29F6E'

if (-not (Test-Path -LiteralPath $archive)) {
    curl.exe --fail --silent --show-error --retry 2 --max-time 180 "https://cef-builds.spotifycdn.com/$cef.tar.bz2" -o $archive
}
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $sha256) {
    throw "CEF archive digest mismatch. Remove the cached archive and retry."
}
if (-not (Test-Path -LiteralPath (Join-Path $cefRoot 'cmake/FindCEF.cmake'))) {
    tar.exe -xf $archive -C $BuildRoot
}

$build = Join-Path $BuildRoot 'build'
cmake -S $PSScriptRoot -B $build -A x64 "-DCEF_ROOT=$cefRoot"
cmake --build $build --config Release --parallel
ctest --test-dir $build -C Release --output-on-failure
