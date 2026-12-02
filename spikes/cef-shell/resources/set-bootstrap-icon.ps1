# Replace the pinned CEF bootstrap's existing group and keep its other resources.
param(
    [Parameter(Mandatory)] [string] $Executable,
    [Parameter(Mandatory)] [string] $Icon
)

$ErrorActionPreference = 'Stop'
# Avoid C# compiler picking up invalid LIB paths from MSBuild (missing ATL in BuildTools)
$oldLib = $env:LIB
$env:LIB = ''
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;

public static class NortIconResources {
    [DllImport("version.dll", CharSet=CharSet.Unicode)]
    public static extern uint GetFileVersionInfoSize(string path, IntPtr ignored);
    [DllImport("version.dll", CharSet=CharSet.Unicode)]
    public static extern bool GetFileVersionInfo(string path, uint ignored, uint size, [Out] byte[] data);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    public static extern IntPtr BeginUpdateResource(string file, bool deleteExistingResources);

    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    public static extern bool UpdateResource(IntPtr update, IntPtr type, IntPtr name,
        ushort language, byte[] data, uint size);

    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    public static extern bool EndUpdateResource(IntPtr update, bool discard);
}
"@

$data = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Icon).Path)
if ($data.Length -lt 6 -or [BitConverter]::ToUInt16($data, 0) -ne 0 -or
    [BitConverter]::ToUInt16($data, 2) -ne 1 -or [BitConverter]::ToUInt16($data, 4) -ne 5) {
    throw 'Expected a five-image Windows icon.'
}
$sizes = @(16, 24, 32, 48, 256)
$group = [byte[]]::new(6 + 14 * $sizes.Count)
[Array]::Copy($data, $group, 6)
$images = @(
    for ($index = 0; $index -lt $sizes.Count; $index++) {
        $entry = 6 + 16 * $index
        $dimension = $sizes[$index] % 256
        if ($entry + 16 -gt $data.Length -or
            $data[$entry] -ne $dimension -or $data[$entry + 1] -ne $dimension) {
            throw 'The ICO is missing a required size.'
        }
        $length = [BitConverter]::ToUInt32($data, $entry + 8)
        $offset = [BitConverter]::ToUInt32($data, $entry + 12)
        if ($length -eq 0 -or $offset -lt 86 -or ([long] $offset + $length) -gt $data.Length) {
            throw 'The ICO contains invalid image bounds.'
        }
        $groupEntry = 6 + 14 * $index
        [Array]::Copy($data, $entry, $group, $groupEntry, 12)
        [BitConverter]::GetBytes([UInt16] ($index + 1)).CopyTo($group, $groupEntry + 12)
        $image = [byte[]]::new($length)
        [Array]::Copy($data, $offset, $image, 0, $length)
        ,$image
    }
)

$update = [NortIconResources]::BeginUpdateResource((Resolve-Path -LiteralPath $Executable).Path, $false)
if ($update -eq [IntPtr]::Zero) {
    throw [ComponentModel.Win32Exception]::new([Runtime.InteropServices.Marshal]::GetLastWin32Error())
}
$discard = $true
try {
    for ($index = 0; $index -lt $images.Count; $index++) {
        if (-not [NortIconResources]::UpdateResource($update, [IntPtr] 3, [IntPtr] ($index + 1),
                1033, $images[$index], $images[$index].Length)) {
            throw [ComponentModel.Win32Exception]::new([Runtime.InteropServices.Marshal]::GetLastWin32Error())
        }
    }
    if (-not [NortIconResources]::UpdateResource($update, [IntPtr] 14, [IntPtr] 32512,
            1033, $group, $group.Length)) {
        throw [ComponentModel.Win32Exception]::new([Runtime.InteropServices.Marshal]::GetLastWin32Error())
    }
    $library = Join-Path (Split-Path -Parent $Executable) 'NORT.dll'
    $size = [NortIconResources]::GetFileVersionInfoSize($library,[IntPtr]::Zero)
    if (!$size) { throw 'Missing NORT version information.' }
    $versionData = [byte[]]::new($size)
    if (![NortIconResources]::GetFileVersionInfo($library,0,$size,$versionData) -or
        ![NortIconResources]::UpdateResource($update,[IntPtr]16,[IntPtr]1,1033,$versionData,$size)) {
        throw 'Could not embed product metadata.'
    }
    $discard = $false
} finally {
    if (-not [NortIconResources]::EndUpdateResource($update, $discard) -and -not $discard) {
        throw [ComponentModel.Win32Exception]::new([Runtime.InteropServices.Marshal]::GetLastWin32Error())
    }
    $env:LIB = $oldLib
}
