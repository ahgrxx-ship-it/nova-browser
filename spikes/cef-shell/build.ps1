param(
    [Parameter(Mandatory)]
    [string] $BuildRoot,
    [ValidateRange(1,64)]
    [int] $Parallel = [Environment]::ProcessorCount,
    [string] $RustupHome,
    [string] $CargoHome
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
# Optional workspace-owned toolchain locations affect this build process only.
if ($RustupHome) { $env:RUSTUP_HOME = (Resolve-Path -LiteralPath $RustupHome).Path }
if ($CargoHome) {
    $env:CARGO_HOME = (Resolve-Path -LiteralPath $CargoHome).Path
    $env:PATH = (Join-Path $env:CARGO_HOME 'bin') + [IO.Path]::PathSeparator + $env:PATH
}
$cargoExecutable = (Get-Command cargo.exe -CommandType Application -ErrorAction Stop).Source
$targets = & rustup target list --installed
if ($LASTEXITCODE -or 'x86_64-pc-windows-msvc' -notin $targets) {
    throw 'The selected Rust toolchain needs x86_64-pc-windows-msvc. Use rustup target add x86_64-pc-windows-msvc for that toolchain.'
}
New-Item -ItemType Directory -Force -Path $BuildRoot | Out-Null
$BuildRoot = (Resolve-Path -LiteralPath $BuildRoot).Path
$cmakeCommand=Get-Command cmake.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
$cmakeExecutable=if ($cmakeCommand) { $cmakeCommand.Source } else { $null }
if (!$cmakeExecutable) {
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $cmakeExecutable=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.CMake.Project -find 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe' | Select-Object -First 1
    }
}
if (!$cmakeExecutable) { throw 'CMake is required (PATH or the installed Visual Studio CMake component).' }
$ctestExecutable=Join-Path (Split-Path -Parent $cmakeExecutable) 'ctest.exe'
$cef = 'cef_binary_156.0.32+g3d1f4ab+chromium-156.0.8078.109_windows64_minimal'
$archive = Join-Path $BuildRoot "$cef.tar.bz2"
$cefRoot = Join-Path $BuildRoot $cef
$sha256 = '6C03B3494D02E9C1A72994C8A5C3E0FDDB25A59898166A054B896A870DA1FF4C'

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
& $cmakeExecutable -S $PSScriptRoot -B $build -A x64 "-DCEF_ROOT=$cefRoot" "-DCARGO_EXECUTABLE=$cargoExecutable"
& $cmakeExecutable --build $build --config Release --parallel $Parallel
& $ctestExecutable --test-dir $build -C Release --output-on-failure
