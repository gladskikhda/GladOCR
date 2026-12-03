#Requires -Version 5.1
<#
.SYNOPSIS
    Builds the DjVuLibre library the application links against on Windows.

.DESCRIPTION
    Upstream ships no CMake build and its Visual Studio solution is 32-bit
    only, so neither can produce the x64 MSVC library the application needs.
    This script fetches the pinned upstream sources and builds them with
    scripts/djvulibre/CMakeLists.txt, which is a CMake wrapper around them.

    The result is a prefix the project finds on its own:
    include/libdjvu, lib/<config>/libdjvulibre.lib, bin/<config>/djvulibre.dll

    vcpkg has to be installed already - scripts/bootstrap-windows.ps1 does
    that and calls this script.

.PARAMETER Prefix
    Where the library is installed. Default: build/deps/djvulibre-msvc-x64.

.PARAMETER SourceDir
    Where the upstream sources are unpacked. Default:
    build/deps/djvulibre-3.5.30.

.PARAMETER VcpkgRoot
    The vcpkg installation that provides libjpeg-turbo. Default: the first
    checkout that can serve the baseline pinned in scripts/djvulibre/vcpkg.json
    - VCPKG_ROOT, then C:\vcpkg, then %LOCALAPPDATA%\GladOCR\vcpkg.

.PARAMETER Configurations
    The configurations to build. Default: Debug and Release.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\bootstrap-djvu-windows.ps1
#>

[CmdletBinding()]
param(
    [string]$Prefix,
    [string]$SourceDir,
    [string]$VcpkgRoot,
    [string[]]$Configurations = @('Debug', 'Release'),
    [string]$Commit = '03e6abd7295c74f795ed70a7118294b25351e0f4'
)

$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$WrapperDir = Join-Path $PSScriptRoot 'djvulibre'

# Read before the MSVC environment is loaded: vcvars64.bat points VCPKG_ROOT
# at the snapshot Visual Studio ships, and that snapshot is no git checkout, so
# it cannot serve the baseline pinned in scripts/djvulibre/vcpkg.json.
$UserVcpkgRoot = $env:VCPKG_ROOT

function Write-Step { param([string]$Text) Write-Host "==> $Text" -ForegroundColor Cyan }
function Write-Note { param([string]$Text) Write-Host "    $Text" }
function Write-Good { param([string]$Text) Write-Host "    $Text" -ForegroundColor Green }
function Write-Alert { param([string]$Text) Write-Host "    $Text" -ForegroundColor Yellow }

function Test-VcpkgServesBaseline {
    param([string]$Root, [string]$Baseline)
    if (-not (Test-Path -LiteralPath (Join-Path $Root '.git'))) { return $false }
    $git = Get-Command git.exe -ErrorAction SilentlyContinue
    if (-not $git) { return $false }
    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        & $git.Source -C $Root cat-file -e "$Baseline^{commit}" 2>$null | Out-Null
        return ($LASTEXITCODE -eq 0)
    } finally {
        $ErrorActionPreference = $previous
    }
}

function Invoke-Native {
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [string[]]$Arguments = @(),
        [string]$WorkingDirectory
    )
    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $code = 1
    try {
        if ($WorkingDirectory) { Push-Location -LiteralPath $WorkingDirectory }
        & $FilePath @Arguments
        $code = $LASTEXITCODE
    } finally {
        if ($WorkingDirectory) { Pop-Location }
        $ErrorActionPreference = $previous
    }
    if ($code -ne 0) { throw "$FilePath failed with exit code $code" }
}

if (-not $Prefix) { $Prefix = Join-Path $RepoRoot 'build\deps\djvulibre-msvc-x64' }
if (-not $SourceDir) { $SourceDir = Join-Path $RepoRoot 'build\deps\djvulibre-3.5.30' }

Write-Step 'DjVuLibre for Windows (MSVC x64)'

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { throw 'vswhere was not found - the Visual Studio 2022 build tools are required.' }
$installation = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) { throw 'the MSVC x64 compiler was not found - install the Visual Studio 2022 build tools with the C++ workload.' }
$vcvars = Join-Path $installation 'VC\Auxiliary\Build\vcvars64.bat'
$previous = $ErrorActionPreference
$ErrorActionPreference = 'Continue'
try {
    $lines = & cmd.exe /c "`"$vcvars`" >nul 2>&1 && set"
} finally {
    $ErrorActionPreference = $previous
}
foreach ($line in $lines) {
    if ($line -match '^([^=][^=]*)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] }
}
Write-Good "MSVC: $((Get-Command cl.exe).Source)"

$ninjaPath = $null
$ninja = Get-Command ninja.exe -ErrorAction SilentlyContinue
if ($ninja) {
    $ninjaPath = $ninja.Source
} else {
    $candidate = 'C:\Qt\Tools\Ninja\ninja.exe'
    if (Test-Path -LiteralPath $candidate) { $ninjaPath = $candidate }
}
if (-not $ninjaPath) { throw 'ninja.exe was not found - the Visual Studio build tools ship one under Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja.' }
$env:PATH = "$(Split-Path -Parent $ninjaPath);$env:PATH"
Write-Good "Ninja: $ninjaPath"

$cmake = Get-Command cmake.exe -ErrorAction SilentlyContinue
if (-not $cmake) { throw 'cmake was not found in PATH.' }

if (-not $VcpkgRoot) {
    $manifest = Get-Content -LiteralPath (Join-Path $WrapperDir 'vcpkg.json') -Raw | ConvertFrom-Json
    $baseline = $manifest.'builtin-baseline'
    $candidates = @()
    if ($UserVcpkgRoot) { $candidates += $UserVcpkgRoot }
    $candidates += 'C:\vcpkg'
    if ($env:LOCALAPPDATA) { $candidates += (Join-Path $env:LOCALAPPDATA 'GladOCR\vcpkg') }
    foreach ($candidate in $candidates) {
        if (-not (Test-Path -LiteralPath (Join-Path $candidate 'scripts\buildsystems\vcpkg.cmake'))) { continue }
        if (-not (Test-VcpkgServesBaseline -Root $candidate -Baseline $baseline)) { continue }
        $VcpkgRoot = (Resolve-Path -LiteralPath $candidate).Path
        break
    }
}
if (-not $VcpkgRoot) { throw 'vcpkg was not found - run scripts\bootstrap-windows.ps1 first.' }
$env:VCPKG_ROOT = $VcpkgRoot
Write-Good "vcpkg: $VcpkgRoot"

$git = Get-Command git.exe -ErrorAction SilentlyContinue
if (-not $git) { throw 'git.exe was not found in PATH.' }

if (-not (Test-Path -LiteralPath (Join-Path $SourceDir 'libdjvu\ddjvuapi.h'))) {
    Write-Step 'Fetching the pinned DjVuLibre sources'
    if (-not (Test-Path -LiteralPath (Join-Path $SourceDir '.git'))) {
        New-Item -ItemType Directory -Path $SourceDir -Force | Out-Null
        Invoke-Native -FilePath $git.Source -Arguments @('init', $SourceDir)
        Invoke-Native -FilePath $git.Source -Arguments @('-C', $SourceDir, 'remote', 'add', 'origin', 'https://git.code.sf.net/p/djvu/djvulibre-git')
    }
    Invoke-Native -FilePath $git.Source -Arguments @('-C', $SourceDir, 'fetch', '--depth', '1', 'origin', $Commit)
    Invoke-Native -FilePath $git.Source -Arguments @('-C', $SourceDir, 'checkout', '--detach', 'FETCH_HEAD')
    Write-Good "sources: $SourceDir"
} else {
    Write-Good "sources: $SourceDir (already there)"
}

$installedDir = Join-Path $RepoRoot 'build\deps\djvulibre-vcpkg'
foreach ($configuration in $Configurations) {
    $buildDir = Join-Path $RepoRoot "build\deps\djvulibre-build\$configuration"
    Write-Step "Building $configuration"
    Invoke-Native -FilePath $cmake.Source -WorkingDirectory $RepoRoot -Arguments @(
        '-S', $WrapperDir,
        '-B', $buildDir,
        '-G', 'Ninja',
        "-DCMAKE_BUILD_TYPE=$configuration",
        "-DCMAKE_TOOLCHAIN_FILE=$($VcpkgRoot -replace '\\', '/')/scripts/buildsystems/vcpkg.cmake",
        "-DDJVULIBRE_SOURCE_DIR=$SourceDir",
        "-DCMAKE_INSTALL_PREFIX=$Prefix",
        "-DVCPKG_INSTALLED_DIR=$installedDir"
    )
    Invoke-Native -FilePath $cmake.Source -Arguments @('--build', $buildDir)
    Invoke-Native -FilePath $cmake.Source -Arguments @('--install', $buildDir)
}

Write-Step 'Done'
Write-Note "prefix: $Prefix"
Write-Note "the project finds it on its own; to point it elsewhere set DJVULIBRE_ROOT"
