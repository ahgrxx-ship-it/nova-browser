param(
    [Parameter(Mandatory)]
    [string] $BuildRoot,
    [ValidateRange(1,64)]
    [int] $Parallel = [Environment]::ProcessorCount
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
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
& $cmakeExecutable -S $PSScriptRoot -B $build -A x64 "-DCEF_ROOT=$cefRoot"
& $cmakeExecutable --build $build --config Release --parallel $Parallel
& $ctestExecutable --test-dir $build -C Release --output-on-failure
