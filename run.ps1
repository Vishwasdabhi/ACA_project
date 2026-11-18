param(
    [switch]$Full,
    [string]$Traces = "",
    [switch]$SkipTests
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$build = Join-Path $root "build"
$predictor = Join-Path $build "predictor.exe"
$sample = Join-Path $root "benchmarks/sample/loops.trace.gz"

function Stop-WithHelp([string]$message) {
    Write-Host "`n$message" -ForegroundColor Red
    Write-Host "Install the MSYS2 UCRT64 compiler, CMake, Ninja and zlib, then reopen this window."
    Write-Host "Setup: https://www.msys2.org/"
    exit 1
}

$msysBin = "C:/msys64/ucrt64/bin"
if (Test-Path $msysBin) { $env:PATH = "$msysBin;$env:PATH" }
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { Stop-WithHelp "CMake was not found." }
if (-not (Get-Command g++ -ErrorAction SilentlyContinue)) { Stop-WithHelp "A C++ compiler (g++) was not found." }
if (-not (Get-Command python -ErrorAction SilentlyContinue)) { Stop-WithHelp "Python 3.11 or newer was not found." }

if (-not (Test-Path (Join-Path $build "CMakeCache.txt"))) {
    Write-Host "Configuring LLBP-X..."
    $configureArgs = @("-S", $root, "-B", $build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release")
    if (Test-Path "C:/msys64/ucrt64") { $configureArgs += "-DCMAKE_PREFIX_PATH=C:/msys64/ucrt64" }
    cmake @configureArgs
    if ($LASTEXITCODE -ne 0) { Stop-WithHelp "CMake configuration failed. Check that the UCRT64 zlib package is installed." }
}

Write-Host "Building LLBP-X..."
cmake --build $build --parallel
if ($LASTEXITCODE -ne 0) { Stop-WithHelp "The build failed. Check the compiler and zlib installation." }

if (-not $SkipTests) {
    Write-Host "Running tests..."
    ctest --test-dir $build --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($Full) {
    if (-not $Traces) { Stop-WithHelp "For -Full, provide a folder of downloaded .trace or .trace.gz files with -Traces." }
    if (-not (Test-Path $Traces -PathType Container)) { Stop-WithHelp "Trace folder not found: $Traces" }
    $tracePath = (Resolve-Path $Traces).Path
    $out = Join-Path $root "results/local-full"
    python (Join-Path $root "scripts/run_experiments.py") --binary $predictor --traces $tracePath --out $out --suite comparison --jobs 2
} else {
    Write-Host "Running the bundled sample trace..."
    & $predictor llbpx $sample
}
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "`nDone. See the JSON output above and the checked-in example results in results/sample/." -ForegroundColor Green
