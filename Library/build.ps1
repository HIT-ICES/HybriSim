<#
.SYNOPSIS
  Build hybrisim_runtime DLL with configurable log level switches.

.EXAMPLE
  # Default build (WARN=ON, INFO=OFF, DEBUG=OFF, using Ninja)
  ./build.ps1

  # Disable INFO logs
  ./build.ps1 -InfoLog OFF

  # Disable WARN and INFO, only error/critical
  ./build.ps1 -WarnLog OFF -InfoLog OFF

  # Enable all logs (including DEBUG/TRACE)
  ./build.ps1 -InfoLog ON -DebugLog ON

  # Force reconfigure (delete CMakeCache.txt but keep deps)
  ./build.ps1 -Reconfigure

  # Specify build type
  ./build.ps1 -BuildType Debug

  # Use Visual Studio as generator
  ./build.ps1 -Generator VS

  # Use Ninja as generator (default)
  ./build.ps1 -Generator Ninja
#>

param(
    [ValidateSet('ON', 'OFF')]
    [string]$WarnLog = 'ON',

    [ValidateSet('ON', 'OFF')]
    [string]$InfoLog = 'OFF',

    [ValidateSet('ON', 'OFF')]
    [string]$DebugLog = 'OFF',

    [ValidateSet('ON', 'OFF')]
    [string]$SafeCheckConfig = 'ON',

    [ValidateSet('ON', 'OFF')]
    [string]$SafeCheckApi = 'OFF',

    [ValidateSet('ON', 'OFF')]
    [string]$SafeCheckInvariant = 'OFF',

    [ValidateSet('Debug', 'Release', 'RelWithDebInfo', 'MinSizeRel')]
    [string]$BuildType = 'Release',

    [ValidateSet('Ninja', 'VS')]
    [string]$Generator = 'Ninja',

    [int]$Jobs = [System.Environment]::ProcessorCount,

    [string]$OutputDir = '',

    [switch]$Reconfigure,

    [switch]$SkipClean
)

$ErrorActionPreference = 'Stop'

$LibDir             = $PSScriptRoot
$BuildDir           = Join-Path $LibDir 'build'
$NinjaToolchainRoot = 'C:\msys64\mingw64'
$NinjaToolchainBin  = Join-Path $NinjaToolchainRoot 'bin'
$RuntimeOutputDir   = if ($OutputDir) {
    if ([System.IO.Path]::IsPathRooted($OutputDir)) {
        [System.IO.Path]::GetFullPath($OutputDir)
    } else {
        [System.IO.Path]::GetFullPath((Join-Path $LibDir $OutputDir))
    }
} else {
    Join-Path $LibDir 'bin'
}

function Convert-ToCMakePath($Path) { $Path -replace '\\', '/' }

# ── Helper: run cmake with exit-code check ──
function Invoke-CMakeStep {
    param(
        [string]$Label,
        [Parameter(ValueFromRemainingArguments)]
        [string[]]$Arguments
    )
    & cmake @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Label failed (exit code $LASTEXITCODE)." }
}

# ── Data-driven option tables ──
$CMakeOptions = [ordered]@{
    HYBRISIM_ENABLE_WARN_LOG      = $WarnLog
    HYBRISIM_ENABLE_INFO_LOG      = $InfoLog
    HYBRISIM_ENABLE_DEBUG_LOG     = $DebugLog
    HYBRISIM_SAFE_CHECK_CONFIG    = $SafeCheckConfig
    HYBRISIM_SAFE_CHECK_API       = $SafeCheckApi
    HYBRISIM_SAFE_CHECK_INVARIANT = $SafeCheckInvariant
}

$ToolMap = [ordered]@{
    C_COMPILER   = 'gcc.exe'
    CXX_COMPILER = 'g++.exe'
    RC_COMPILER  = 'windres.exe'
    AR           = 'gcc-ar.exe'
    RANLIB       = 'gcc-ranlib.exe'
    NM           = 'gcc-nm.exe'
    OBJDUMP      = 'objdump.exe'
    STRIP        = 'strip.exe'
    MAKE_PROGRAM = 'ninja.exe'
}

# Keep the MWORKS loader on the same MinGW64 runtime chain used by the build.
# Without local copies, Windows may pick MWORKS/Git DLLs with identical names
# but incompatible exports.
$NinjaRuntimeDlls = @(
    'libduckdb.dll',
    'libwinpthread-1.dll',
    'libgcc_s_seh-1.dll',
    'libstdc++-6.dll',
    'libnghttp2-14.dll',
    'zlib1.dll',
    'libssh2-1.dll',
    'libidn2-0.dll',
    'libunistring-5.dll',
    'libintl-8.dll',
    'libiconv-2.dll',
    'libbrotlidec.dll',
    'libbrotlicommon.dll',
    'libzstd.dll',
    'libcrypto-3-x64.dll'
)

function Copy-NinjaRuntimeDlls {
    New-Item -Path $RuntimeOutputDir -ItemType Directory -Force | Out-Null
    foreach ($dll in $NinjaRuntimeDlls) {
        $source = Join-Path $NinjaToolchainBin $dll
        $destination = Join-Path $RuntimeOutputDir $dll
        if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
            throw "Required MinGW64 runtime DLL not found: $source"
        }
        Copy-Item -LiteralPath $source -Destination $destination -Force
        $sourceHash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
        $destinationHash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
        if ($sourceHash -ne $destinationHash) {
            throw "Runtime DLL hash mismatch after copy: $dll"
        }
    }
    Write-Host "[build] Copied $($NinjaRuntimeDlls.Count) MinGW64 runtime DLLs to $RuntimeOutputDir" -ForegroundColor Cyan
}

# ── 1. Prepare build directory ──
New-Item -Path $BuildDir -ItemType Directory -Force | Out-Null

# ── 2. Clear CMake cache if needed ──
$CacheFile = Join-Path $BuildDir 'CMakeCache.txt'
if ($Reconfigure -and (Test-Path $CacheFile)) {
    Remove-Item $CacheFile -Force
    Write-Host "[build] Deleted CMakeCache.txt (deps preserved)" -ForegroundColor Yellow
}

# ── 3. Resolve CMake generator ──
Push-Location $BuildDir

$CMakeGenerator = if ($Generator -eq 'VS') {
    $vs = (cmake --help 2>&1 | Select-String 'Visual Studio \d+ \d+').Line | Select-Object -First 1
    if (-not $vs) { throw "No Visual Studio CMake generator found." }
    $vs
} else {
    'Ninja'
}

# ── 4. Build configure args ──
$ConfigureArgs = @($LibDir, '-G', $CMakeGenerator)
foreach ($kv in $CMakeOptions.GetEnumerator()) {
    $ConfigureArgs += "-D$($kv.Key)=$($kv.Value)"
}
$ConfigureArgs += "-DCMAKE_BUILD_TYPE=$BuildType"
if ($OutputDir) {
    $ConfigureArgs += "-DHYBRISIM_OUTPUT_DIR=$(Convert-ToCMakePath $OutputDir)"
} else {
    $ConfigureArgs += '-DHYBRISIM_OUTPUT_DIR='
}

$OriginalPath = $env:PATH
try {
    if ($Generator -eq 'Ninja') {
        foreach ($kv in $ToolMap.GetEnumerator()) {
            $exePath = Join-Path $NinjaToolchainBin $kv.Value
            if (-not (Test-Path $exePath)) {
                throw "Required toolchain tool not found: $exePath"
            }
            $ConfigureArgs += "-DCMAKE_$($kv.Key)=$(Convert-ToCMakePath $exePath)"
        }
        $env:PATH = "$NinjaToolchainBin;$OriginalPath"
    }

    # ── Print summary ──
    Write-Host ""
    Write-Host "=== CMake Configure ===" -ForegroundColor Cyan
    foreach ($kv in $CMakeOptions.GetEnumerator()) {
        $label = ($kv.Key -split '_')[-2..-1] -join '_'
        Write-Host ("  {0,-17} = {1}" -f $label, $kv.Value)
    }
    Write-Host ("  {0,-17} = {1}" -f 'BuildType', $BuildType)
    Write-Host ("  {0,-17} = {1}" -f 'Generator', $CMakeGenerator)
    if ($Generator -eq 'Ninja') {
        Write-Host ("  {0,-17} = {1}" -f 'ToolchainRoot', $NinjaToolchainRoot)
    }
    Write-Host ""

    # ── Configure + Build ──
    Invoke-CMakeStep 'CMake configure' @ConfigureArgs

    Write-Host ""
    Write-Host "=== Building ===" -ForegroundColor Cyan
    if (-not $SkipClean) {
        Invoke-CMakeStep 'Clean' --build . --target clean
    }
    Invoke-CMakeStep 'Build' --build . -j $Jobs
    if ($Generator -eq 'Ninja') {
        Copy-NinjaRuntimeDlls
    }
}
finally {
    $env:PATH = $OriginalPath
    Pop-Location
}

Write-Host ""
Write-Host "=== Build Succeeded ===" -ForegroundColor Green
Write-Host "  WARN_LOG=$WarnLog  INFO_LOG=$InfoLog  DEBUG_LOG=$DebugLog" -ForegroundColor Green
