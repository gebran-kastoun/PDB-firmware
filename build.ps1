# Usage:  .\build.ps1 test  |  .\build.ps1 firmware  |  .\build.ps1 release  |  .\build.ps1 all
# Finds CMake and Ninja on PATH or inside Visual Studio.
param([ValidateSet('test', 'firmware', 'release', 'all')][string]$What = 'all')
$ErrorActionPreference = 'Stop'

function Find-Tool($name, $vsRelative) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -property installationPath
        $path = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\$vsRelative"
        if ($vs -and (Test-Path $path)) { return $path }
    }
    throw "$name not found. Install it or add it to PATH."
}
function Invoke-Checked($exe, $arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

$cmake = Find-Tool 'cmake' 'CMake\bin\cmake.exe'
Push-Location $PSScriptRoot
try {
    if ($What -in 'test', 'all') {
        Invoke-Checked $cmake @('--preset', 'host')
        Invoke-Checked $cmake @('--build', '--preset', 'host')
        $ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
        Invoke-Checked $ctest @('--preset', 'host')
    }
    $presets = @{ firmware = @('firmware'); release = @('firmware-release'); all = @('firmware'); test = @() }[$What]
    foreach ($preset in $presets) {
        $ninja = Find-Tool 'ninja' 'Ninja\ninja.exe'
        Invoke-Checked $cmake @('--preset', $preset, "-DCMAKE_MAKE_PROGRAM=$ninja")
        Invoke-Checked $cmake @('--build', '--preset', $preset)
    }
} finally { Pop-Location }
