[CmdletBinding()]
param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",
    [string]$BuildDirectory = "build"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    cmake -S . -B $BuildDirectory -A Win32
    if ($LASTEXITCODE -ne 0) {
        throw "CMake configuration failed with exit code $LASTEXITCODE."
    }

    cmake --build $BuildDirectory --config $Configuration --parallel
    if ($LASTEXITCODE -ne 0) {
        throw "Build failed with exit code $LASTEXITCODE."
    }

    $dll = Join-Path $BuildDirectory (Join-Path $Configuration "dinput8.dll")
    if (!(Test-Path -LiteralPath $dll -PathType Leaf)) {
        throw "Build completed but output DLL was not found: $dll"
    }

    $hash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    Write-Host "Built x86 proxy: $dll"
    Write-Host "SHA256: $hash"
}
finally {
    Pop-Location
}
