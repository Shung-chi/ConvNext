# CPU regression: both variants at the assignment shape, the small smoke shape
# used by co-simulation, and the erf (non-LUT) GELU path.
param([string]$Compiler = '',
      [string]$BuildRoot = '')
$ErrorActionPreference = 'Stop'
if (-not $BuildRoot) {
    $root = if ($env:CONVNEXT_BUILD_ROOT) { $env:CONVNEXT_BUILD_ROOT } else { Join-Path $env:SystemDrive 'convnext_hls_build' }
    $BuildRoot = Join-Path $root 'cpu'
}
if (-not $Compiler) {
    $found = Get-Command g++ -ErrorAction SilentlyContinue
    $Compiler = if ($found) { $found.Source } else { 'C:\Strawberry\c\bin\g++.exe' }
}
if (-not (Get-Command $Compiler -ErrorAction SilentlyContinue)) {
    throw "Cannot find C++ compiler: $Compiler (pass -Compiler)"
}
New-Item -ItemType Directory -Path $BuildRoot -Force | Out-Null
foreach ($name in @('convnext.h','convnext.cpp','test_convnext.cpp','gelu_lut.inc')) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $BuildRoot -Force
}
$small = @('-DCN_C=8','-DCN_H=5','-DCN_W=6','-DCN_TB_QUICK')
$configs = [ordered]@{
    'baseline'        = @('-DCN_OPT=0')
    'optimized'       = @('-DCN_OPT=1')
    'smoke_baseline'  = @('-DCN_OPT=0') + $small
    'smoke_optimized' = @('-DCN_OPT=1') + $small
    'optimized_erf'   = @('-DCN_OPT=1','-DCN_GELU_LUT=0','-DCN_TB_QUICK')
}
foreach ($name in $configs.Keys) {
    Write-Host "=== $name ==="
    $exe = Join-Path $BuildRoot "test_$name.exe"
    & $Compiler -std=c++11 -O2 -Wall -Wextra -Wno-unknown-pragmas -Wno-unused-label @($configs[$name]) `
        (Join-Path $BuildRoot 'convnext.cpp') (Join-Path $BuildRoot 'test_convnext.cpp') -o $exe
    if ($LASTEXITCODE -ne 0) { throw "C++ compilation failed for $name" }
    & $exe
    if ($LASTEXITCODE -ne 0) { throw "CPU tests failed for $name" }
}
Write-Host "All CPU configurations passed."
