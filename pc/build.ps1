<#
.SYNOPSIS
    Builds the Shadow the Hedgehog PC port (32-bit Windows, clang-cl).

.DESCRIPTION
    Finds Visual Studio 2022 (or its Build Tools) with the C++ and Clang components, loads its
    x86 environment, then configures and builds pc/ with CMake and Ninja into build/pc.

.PARAMETER Status
    Instead of building, compile every ported decomp unit on its own and write pc/STATUS.md.

.PARAMETER Link
    After building, link every game unit whole and write pc/LINK.md: the symbols the port still
    has to provide (pc/tools/link_report.py).

.PARAMETER Config
    CMake build type: RelWithDebInfo (default), Debug or Release.

.EXAMPLE
    pc\build.ps1            # configure and build build\pc\ShadowPC.exe
    pc\build.ps1 -Status    # refresh pc\STATUS.md
    pc\build.ps1 -Link      # build, then refresh pc\LINK.md
#>
param(
    [switch]$Status,
    [switch]$Link,
    [string]$Config = "RelWithDebInfo",
    [string]$Filter = ""
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    throw "Visual Studio 2022 Build Tools are not installed (see pc/README.md)."
}
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "No Visual Studio install with the C++ x86/x64 tools was found." }

# Load the x86 developer environment into this PowerShell process.
$vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvarsall.bat"
$envDump = cmd /c "`"$vcvars`" x86 >nul 2>&1 && set"
foreach ($line in $envDump) {
    if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2]) }
}
# clang-cl ships with the "C++ Clang tools" component; CMake and Ninja with "C++ CMake tools".
$llvm = Join-Path $vs "VC\Tools\Llvm\bin"
$cmakeBin = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
$ninjaBin = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"
$env:PATH = "$llvm;$cmakeBin;$ninjaBin;$env:PATH"
if (-not (Get-Command clang-cl -ErrorAction SilentlyContinue)) { throw "clang-cl was not found under $llvm." }

Push-Location $root
try {
    python pc/tools/gen_units.py | Out-Null
    if ($Status) {
        $statusArgs = @("pc/tools/port_status.py")
        if ($Filter) { $statusArgs += @("--filter", $Filter) }
        python @statusArgs
        exit $LASTEXITCODE
    }
    cmake -S pc -B build/pc -G Ninja "-DCMAKE_BUILD_TYPE=$Config" -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    cmake --build build/pc
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    if ($Link) {
        python pc/tools/link_report.py
    }
    exit $LASTEXITCODE
}
finally {
    Pop-Location
}
