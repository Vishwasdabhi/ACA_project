#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD="$ROOT/build"
PREDICTOR="$BUILD/predictor"

usage() {
  cat <<'EOF'
Usage:
  ./run.sh                         Build, test, and run the bundled sample
  ./run.sh --full TRACE_DIRECTORY  Build, test, and compare predictors on traces
  ./run.sh --skip-tests             Skip CTest for a quicker rerun
EOF
}

FULL=0
SKIP_TESTS=0
TRACES=""
while (($#)); do
  case "$1" in
    --full)
      (($# >= 2)) || { echo "--full requires a trace directory" >&2; exit 2; }
      FULL=1
      TRACES="$2"
      shift 2
      ;;
    --skip-tests) SKIP_TESTS=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
  esac
done

missing=()
for tool in cmake ninja g++ python3; do
  command -v "$tool" >/dev/null 2>&1 || missing+=("$tool")
done
if ((${#missing[@]})); then
  echo "Missing required tools: ${missing[*]}" >&2
  echo "On Ubuntu/Debian, install them with:" >&2
  echo "  sudo apt install build-essential cmake ninja-build zlib1g-dev python3" >&2
  exit 1
fi

python3 - <<'PY'
import sys
if sys.version_info < (3, 11):
    raise SystemExit("Python 3.11 or newer is required")
PY

if [[ ! -f "$BUILD/CMakeCache.txt" ]]; then
  echo "Configuring LLBP-X..."
  cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release
fi

echo "Building LLBP-X..."
cmake --build "$BUILD" --parallel

if (( ! SKIP_TESTS )); then
  echo "Running tests..."
  ctest --test-dir "$BUILD" --output-on-failure
fi

if (( FULL )); then
  [[ -d "$TRACES" ]] || { echo "Trace directory not found: $TRACES" >&2; exit 1; }
  python3 "$ROOT/scripts/run_experiments.py" --binary "$PREDICTOR" --traces "$TRACES" --out "$ROOT/results/local-full" --suite comparison --jobs 2
else
  echo "Running the bundled sample trace..."
  "$PREDICTOR" llbpx "$ROOT/benchmarks/sample/loops.trace.gz"
fi

echo "Done. Example results are in results/sample/."
