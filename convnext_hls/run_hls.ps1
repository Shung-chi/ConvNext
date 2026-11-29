param(
    [ValidateSet('csim','synth','cosim','smoke','export','impl')]
    [string]$Mode = 'csim',
    [ValidateSet('baseline','optimized')]
    [string]$Variant = 'optimized',
    [string]$Part = 'xc7z020clg400-1',
    [ValidateRange(1,1000)] [int]$ClockNs = 25,
    [string]$Hls = 'C:\Xilinx\Vitis_HLS\2021.2\bin\vitis_hls.bat',
    # Default: $env:CONVNEXT_BUILD_ROOT, else <system drive>\convnext_hls_build.
    # Keep it short and ASCII-only; Vitis 2021.2 breaks on long/Unicode paths.
    [string]$BuildRoot = '',
    # By default csim runs before csim/synth/cosim/smoke and is skipped for
    # export/impl. -SkipCsim saves time but collect_reports.py then refuses
    # the synthesis results because no matching C simulation log exists.
    [switch]$SkipCsim
)
$ErrorActionPreference = 'Stop'
if (-not $BuildRoot) {
    $BuildRoot = if ($env:CONVNEXT_BUILD_ROOT) { $env:CONVNEXT_BUILD_ROOT } else { Join-Path $env:SystemDrive 'convnext_hls_build' }
}
if (-not (Test-Path -LiteralPath $Hls)) { throw "Cannot find HLS: $Hls" }
# Vitis 2021.2 may fail on Unicode source paths, so use an ASCII staging folder.
if ($BuildRoot -match '[^\x00-\x7F]') { throw 'BuildRoot must use ASCII characters (pass -BuildRoot).' }
if ($Part -notmatch '^[A-Za-z0-9_-]+$') { throw 'Invalid FPGA part name.' }
New-Item -ItemType Directory -Path $BuildRoot -Force | Out-Null
# Smoke runs get their own staging folder so their vitis_hls.log and
# run_config.tcl never overwrite those of the full-size synthesis.
$stageName = if ($Mode -eq 'smoke') { "${Variant}_smoke" } else { $Variant }
$stage = Join-Path $BuildRoot $stageName
New-Item -ItemType Directory -Path $stage -Force | Out-Null
foreach ($name in @('convnext.h','convnext.cpp','test_convnext.cpp','gelu_lut.inc','run_hls.tcl')) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $stage -Force
}
$runCsim = if ($SkipCsim -or $Mode -in @('export','impl')) { 0 } else { 1 }
Set-Content -LiteralPath (Join-Path $stage 'run_config.tcl') -Encoding ascii `
    -Value @("set mode $Mode", "set variant $Variant", "set part $Part",
             "set clock_ns $ClockNs", "set run_csim $runCsim")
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
