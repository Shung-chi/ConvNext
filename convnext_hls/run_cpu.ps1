param([string]$Compiler = 'C:\Strawberry\c\bin\g++.exe',
      [string]$BuildRoot = 'D:\Shung\Vitis\convnext_y2627_build\cpu')
$ErrorActionPreference = 'Stop'
$build = $BuildRoot
New-Item -ItemType Directory -Path $build -Force | Out-Null
foreach ($name in @('convnext.h','convnext.cpp','test_convnext.cpp','gelu_lut.inc')) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $build -Force
}
foreach ($opt in @(0,1)) {
    $exe = Join-Path $build "test_opt$opt.exe"
    & $Compiler -std=c++11 -O2 -Wall -Wextra -Wno-unknown-pragmas -Wno-unused-label "-DCN_OPT=$opt" `
        (Join-Path $build 'convnext.cpp') (Join-Path $build 'test_convnext.cpp') -o $exe
    if ($LASTEXITCODE -ne 0) { throw 'C++ compilation failed' }
    & $exe
    if ($LASTEXITCODE -ne 0) { throw "CPU tests failed for CN_OPT=$opt" }
}
