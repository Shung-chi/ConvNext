param(
    [ValidateSet('csim','synth','cosim','smoke','export','impl')]
    [string]$Mode = 'csim',
    [ValidateSet('baseline','optimized')]
    [string]$Variant = 'optimized',
    [string]$Part = 'xc7z020clg400-1',
    [ValidateRange(1,1000)] [int]$ClockNs = 25,
    [string]$Hls = 'C:\Xilinx\Vitis_HLS\2021.2\bin\vitis_hls.bat',
    [string]$BuildRoot = 'D:\Shung\Vitis\convnext_y2627_build'
)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath $Hls)) { throw "Cannot find HLS: $Hls" }
# Vitis 2021.2 may fail on Unicode source paths, so use an ASCII staging folder.
if ($BuildRoot -match '[^\x00-\x7F]') { throw 'BuildRoot must use ASCII characters.' }
if ($Part -notmatch '^[A-Za-z0-9_-]+$') { throw 'Invalid FPGA part name.' }
New-Item -ItemType Directory -Path $BuildRoot -Force | Out-Null
$stage = Join-Path $BuildRoot $Variant
New-Item -ItemType Directory -Path $stage -Force | Out-Null
foreach ($name in @('convnext.h','convnext.cpp','test_convnext.cpp','gelu_lut.inc','run_hls.tcl')) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $stage -Force
}
Set-Content -LiteralPath (Join-Path $stage 'run_config.tcl') -Encoding ascii `
    -Value @("set mode $Mode", "set variant $Variant", "set part $Part", "set clock_ns $ClockNs")
$marker = Join-Path $stage "${Mode}_${Variant}.ok"
if (Test-Path -LiteralPath $marker) { Remove-Item -LiteralPath $marker }
Push-Location -LiteralPath $stage
try {
    & $Hls -f run_hls.tcl
    # Some versions of the vendor .bat launcher do not propagate errorlevel.
    if (-not (Test-Path -LiteralPath $marker)) {
        throw "HLS did not finish successfully. Inspect $stage\vitis_hls.log"
    }
    $projectName = "project_${Variant}"
    if ($Mode -eq 'smoke') { $projectName += '_smoke' }
    Write-Host "Completed. Reports and RTL: $stage\$projectName\solution1"
} finally { Pop-Location }
