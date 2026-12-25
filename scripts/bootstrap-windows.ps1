#Requires -Version 5.1
<#
.SYNOPSIS
    Prepares a Windows build environment for GladOCR and configures the build tree.

.DESCRIPTION
    A clean checkout carries no C++ dependency: ZLIB comes from vcpkg, and
    vcpkg itself is not part of the repository. This script closes that gap in
    one run - it finds the MSVC toolchain, Qt and Ninja, installs vcpkg at the
    baseline pinned in vcpkg.json, installs the declared dependencies and
    configures the dev-win preset.

    Apart from the build tree in build/, nothing inside the repository is
    changed.

.PARAMETER QtPrefix
    The Qt installation to build against. Default: the newest 6.10+ kit with
    an msvc2022_64 directory under C:\Qt.

.PARAMETER VcpkgRoot
    Where vcpkg lives. Default: VCPKG_ROOT, then C:\vcpkg, then
    %LOCALAPPDATA%\GladOCR\vcpkg - the first writable one is used.

.PARAMETER Triplet
    The vcpkg triplet. Default: x64-windows (MSVC 64-bit).

.PARAMETER CheckOnly
    Report the environment and exit without changing anything.

.PARAMETER SkipVcpkgInstall
    Do not install vcpkg or the dependencies; use what is already there.

.PARAMETER SkipDjvu
    Do not build DjVuLibre; the application is built without .djvu input
    support.

.PARAMETER SkipConfigure
    Install the dependencies but do not configure the build tree.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\bootstrap-windows.ps1

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\bootstrap-windows.ps1 -CheckOnly
#>

[CmdletBinding()]
param(
    [string]$QtPrefix,
    [string]$VcpkgRoot,
    [string]$Triplet = 'x64-windows',
    [switch]$CheckOnly,
    [switch]$SkipVcpkgInstall,
    [switch]$SkipDjvu,
    [switch]$SkipConfigure
)

$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$ManifestPath = Join-Path $RepoRoot 'vcpkg.json'
$PresetsPath = Join-Path $RepoRoot 'CMakePresets.json'

# Read before the MSVC environment is loaded: vcvars64.bat points VCPKG_ROOT
# at the snapshot Visual Studio ships, and that snapshot is no git checkout, so
# it cannot serve the baseline pinned in vcpkg.json.
$UserVcpkgRoot = $env:VCPKG_ROOT

function Write-Step { param([string]$Text) Write-Host "==> $Text" -ForegroundColor Cyan }
function Write-Note { param([string]$Text) Write-Host "    $Text" }
function Write-Good { param([string]$Text) Write-Host "    $Text" -ForegroundColor Green }
function Write-Alert { param([string]$Text) Write-Host "    $Text" -ForegroundColor Yellow }
function Write-Bad { param([string]$Text) Write-Host "    $Text" -ForegroundColor Red }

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

function Import-MsvcEnvironment {
    if (Get-Command cl.exe -ErrorAction SilentlyContinue) { return $true }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) { return $false }
    $installation = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $installation) { return $false }
    $vcvars = Join-Path $installation 'VC\Auxiliary\Build\vcvars64.bat'
    if (-not (Test-Path -LiteralPath $vcvars)) { return $false }
    Write-Note "loading the MSVC environment from $vcvars"
    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $lines = & cmd.exe /c "`"$vcvars`" >nul 2>&1 && set"
    } finally {
        $ErrorActionPreference = $previous
    }
    foreach ($line in $lines) {
        if ($line -match '^([^=][^=]*)=(.*)$') {
            Set-Item -Path "env:$($matches[1])" -Value $matches[2]
        }
    }
    return [bool](Get-Command cl.exe -ErrorAction SilentlyContinue)
}

function Test-QtPrefix {
    param([string]$Prefix)
    return (Test-Path -LiteralPath (Join-Path $Prefix 'lib\cmake\Qt6\Qt6Config.cmake'))
}

function Test-QtVersion {
    param([string]$Prefix)
    $version = Split-Path -Leaf (Split-Path -Parent $Prefix)
    if ($version -notmatch '^(\d+)\.(\d+)\.(\d+)$') { return $false }
    return ([int]$matches[1] -gt 6) -or ([int]$matches[1] -eq 6 -and [int]$matches[2] -ge 10)
}

function Find-QtPrefix {
    param([string]$Explicit)
    if ($Explicit) {
        if (Test-QtPrefix -Prefix $Explicit) { return (Resolve-Path -LiteralPath $Explicit).Path }
        return $null
    }
    $candidates = @('C:\Qt\6.10.3\msvc2022_64')
    if (Test-Path -LiteralPath 'C:\Qt') {
        foreach ($dir in (Get-ChildItem -LiteralPath 'C:\Qt' -Directory | Sort-Object -Property Name -Descending)) {
            if ($dir.Name -match '^\d+\.\d+\.\d+$') {
                $candidates += (Join-Path $dir.FullName 'msvc2022_64')
            }
        }
    }
    foreach ($candidate in $candidates) {
        if (-not (Test-QtPrefix -Prefix $candidate)) { continue }
        if (-not (Test-QtVersion -Prefix $candidate)) { continue }
        return (Resolve-Path -LiteralPath $candidate).Path
    }
    return $null
}

function Find-Ninja {
    $command = Get-Command ninja.exe -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    $candidate = 'C:\Qt\Tools\Ninja\ninja.exe'
    if (Test-Path -LiteralPath $candidate) { return $candidate }
    return $null
}

function Find-Cmake {
    $command = Get-Command cmake.exe -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    foreach ($candidate in @('C:\Qt\Tools\CMake_64\bin\cmake.exe', 'C:\Program Files\CMake\bin\cmake.exe')) {
        if (Test-Path -LiteralPath $candidate) { return $candidate }
    }
    return $null
}

function Get-VcpkgRoots {
    param([string]$Explicit)
    $roots = @()
    if ($Explicit) { $roots += $Explicit }
    if ($UserVcpkgRoot) { $roots += $UserVcpkgRoot }
    $roots += 'C:\vcpkg'
    if ($env:LOCALAPPDATA) { $roots += (Join-Path $env:LOCALAPPDATA 'GladOCR\vcpkg') }
    return $roots
}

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

function Find-VcpkgRoot {
    param([string]$Explicit, [string]$Baseline)
    foreach ($root in (Get-VcpkgRoots -Explicit $Explicit)) {
        if (-not (Test-Path -LiteralPath (Join-Path $root 'scripts\buildsystems\vcpkg.cmake'))) { continue }
        if (-not (Test-VcpkgServesBaseline -Root $root -Baseline $Baseline)) { continue }
        return (Resolve-Path -LiteralPath $root).Path
    }
    return $null
}

function Test-DirectoryWritable {
    param([string]$Path)
    $target = $Path
    while (-not (Test-Path -LiteralPath $target)) {
        $parent = Split-Path -Parent $target
        if (-not $parent -or $parent -eq $target) { return $false }
        $target = $parent
    }
    try {
        $probe = Join-Path $target ('.gladocr-write-probe-' + [guid]::NewGuid().ToString('N'))
        [System.IO.File]::WriteAllText($probe, 'probe')
        [System.IO.File]::Delete($probe)
        return $true
    } catch {
        return $false
    }
}

function Select-VcpkgInstallRoot {
    param([string]$Explicit)
    foreach ($root in (Get-VcpkgRoots -Explicit $Explicit)) {
        if (Test-DirectoryWritable -Path $root) { return $root }
    }
    return (Join-Path $env:LOCALAPPDATA 'GladOCR\vcpkg')
}

function Install-Vcpkg {
    param([string]$Root, [string]$Baseline)
    $git = Get-Command git.exe -ErrorAction SilentlyContinue
    if (-not $git) { throw 'git.exe was not found in PATH - vcpkg is installed from its git repository.' }
    if (-not (Test-Path -LiteralPath $Root)) {
        New-Item -ItemType Directory -Path $Root -Force | Out-Null
    }
    if (-not (Test-Path -LiteralPath (Join-Path $Root '.git'))) {
        Invoke-Native -FilePath $git.Source -Arguments @('init', $Root)
        Invoke-Native -FilePath $git.Source -Arguments @('-C', $Root, 'remote', 'add', 'origin', 'https://github.com/microsoft/vcpkg.git')
    }
    Write-Note "fetching the pinned vcpkg baseline $Baseline"
    Invoke-Native -FilePath $git.Source -Arguments @('-C', $Root, 'fetch', '--depth', '1', 'origin', $Baseline)
    Invoke-Native -FilePath $git.Source -Arguments @('-C', $Root, 'checkout', '--detach', 'FETCH_HEAD')
    $bootstrap = Join-Path $Root 'bootstrap-vcpkg.bat'
    if (-not (Test-Path -LiteralPath $bootstrap)) { throw "bootstrap-vcpkg.bat was not found in $Root" }
    Invoke-Native -FilePath $bootstrap -Arguments @('-disableMetrics')
}

Write-Step 'GladOCR bootstrap (Windows)'
Write-Note "repository: $RepoRoot"

if (-not (Test-Path -LiteralPath $ManifestPath)) { throw "vcpkg.json was not found in $RepoRoot" }
$manifest = Get-Content -LiteralPath $ManifestPath -Raw | ConvertFrom-Json
$baseline = $manifest.'builtin-baseline'
if (-not $baseline) { throw 'vcpkg.json declares no builtin-baseline' }

Write-Step 'Environment'
$msvcReady = Import-MsvcEnvironment
if ($msvcReady) {
    Write-Good "MSVC: $((Get-Command cl.exe).Source)"
} else {
    Write-Bad 'MSVC: not found (install the VS 2022 build tools with the C++ workload)'
}

$qt = Find-QtPrefix -Explicit $QtPrefix
if ($qt) {
    Write-Good "Qt: $qt"
} else {
    Write-Bad "Qt: not found (looked for 6.10+ msvc2022_64 kits under C:\Qt)"
}

$ninja = Find-Ninja
if ($ninja) {
    Write-Good "Ninja: $ninja"
} else {
    Write-Bad 'Ninja: not found (the dev-win preset needs it - Qt Tools -> Ninja)'
}

$vcpkgRoot = Find-VcpkgRoot -Explicit $VcpkgRoot -Baseline $baseline
if ($vcpkgRoot) {
    Write-Good "vcpkg: $vcpkgRoot"
} else {
    Write-Note "vcpkg: not installed yet, it goes to $(Select-VcpkgInstallRoot -Explicit $VcpkgRoot)"
}

$gladllmCmake = Join-Path $RepoRoot 'extern\gladllm\CMakeLists.txt'
$gladllmReady = Test-Path -LiteralPath $gladllmCmake
if ($gladllmReady) {
    Write-Good 'gladllm submodule: initialized'
} else {
    Write-Note 'gladllm submodule: not initialized yet, it will be fetched via git submodule update --init --recursive'
}

if ($CheckOnly) {
    Write-Step 'Check only - nothing was changed'
    exit 0
}

if (-not $gladllmReady) {
    Write-Step 'Initializing git submodules (extern/gladllm)'
    Invoke-Native -FilePath 'git' -Arguments @('submodule', 'update', '--init', '--recursive') -WorkingDirectory $RepoRoot
    if (-not (Test-Path -LiteralPath $gladllmCmake)) {
        throw 'extern/gladllm/CMakeLists.txt is still missing after git submodule update --init --recursive'
    }
    Write-Good 'gladllm submodule initialized'
}

if (-not $msvcReady) {
    throw 'The MSVC toolchain is required to build the dependency. Install the Visual Studio 2022 build tools with the C++ workload and run this script again.'
}

if (-not $vcpkgRoot) {
    $vcpkgRoot = Select-VcpkgInstallRoot -Explicit $VcpkgRoot
    Write-Step "Installing vcpkg into $vcpkgRoot"
    Install-Vcpkg -Root $vcpkgRoot -Baseline $baseline
    Write-Good "vcpkg installed: $vcpkgRoot"
}
$env:VCPKG_ROOT = $vcpkgRoot

$presets = Get-Content -LiteralPath $PresetsPath -Raw | ConvertFrom-Json
$preset = $presets.configurePresets | Where-Object { $_.name -eq 'dev-win' }
if (-not $preset) { throw 'the dev-win preset is missing from CMakePresets.json' }
$binaryDir = $preset.binaryDir.Replace('${sourceDir}', $RepoRoot)
$installedDir = Join-Path $binaryDir 'vcpkg_installed'

if (-not $SkipVcpkgInstall) {
    Write-Step "Installing the dependencies declared in vcpkg.json (triplet $Triplet)"
    $env:VCPKG_INSTALLED_DIR = $installedDir
    Invoke-Native -FilePath (Join-Path $vcpkgRoot 'vcpkg.exe') `
        -Arguments @('install', '--triplet', $Triplet, "--x-install-root=$installedDir") `
        -WorkingDirectory $RepoRoot
    Write-Good "dependencies installed into $installedDir"
}

if ([Environment]::GetEnvironmentVariable('VCPKG_ROOT', 'User') -ne $vcpkgRoot) {
    [Environment]::SetEnvironmentVariable('VCPKG_ROOT', $vcpkgRoot, 'User')
    Write-Good "VCPKG_ROOT set for the current user: $vcpkgRoot"
}

if (-not $SkipDjvu) {
    Write-Step 'Building DjVuLibre (the .djvu input support)'
    & (Join-Path $PSScriptRoot 'bootstrap-djvu-windows.ps1') -VcpkgRoot $vcpkgRoot
    Write-Good 'DjVuLibre is ready'
}

if ($SkipConfigure) {
    Write-Step 'Done - the build tree was not configured ( -SkipConfigure )'
    exit 0
}

if (-not $qt) { throw 'Qt 6.10 or newer with the msvc2022_64 kit is required to configure the build tree. Install it or pass -QtPrefix.' }
if (-not $ninja) { throw 'Ninja is required by the dev-win preset. Install it (Qt Tools -> Ninja) or put ninja.exe on PATH.' }

$cmake = Find-Cmake
if (-not $cmake) { throw 'cmake was not found in PATH.' }

$ninjaDirectory = Split-Path -Parent $ninja
if ($env:PATH -notlike "*$ninjaDirectory*") { $env:PATH = "$ninjaDirectory;$env:PATH" }

Write-Step "Configuring $binaryDir"
Invoke-Native -FilePath $cmake -WorkingDirectory $RepoRoot -Arguments @(
    '--preset', 'dev-win',
    "-DCMAKE_PREFIX_PATH=$qt",
    "-DVCPKG_INSTALLED_DIR=$installedDir"
)

Write-Step 'Done'
Write-Note "Qt:    $qt"
Write-Note "vcpkg: $vcpkgRoot"
Write-Note "tree:  $binaryDir"
Write-Note 'next:  cmake --build --preset dev-win'
Write-Note '       ctest --test-dir build\win-msvc2022'
