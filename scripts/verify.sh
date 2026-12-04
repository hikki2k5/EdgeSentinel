#!/usr/bin/env bash
set -euo pipefail

usage() {
  echo "usage: $0 --phase {1|2}" >&2
}

phase=""
if [[ $# -eq 2 && "$1" == "--phase" ]]; then
  phase="$2"
else
  usage
  exit 64
fi

if [[ "$phase" == "2" ]]; then
  echo "BLOCKED: Phase 2 is not implemented; current approved milestone is M0." >&2
  exit 2
fi
if [[ "$phase" != "1" ]]; then
  usage
  exit 64
fi

for tool in cmake ninja git; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "BLOCKED: required tool not found: $tool" >&2
    exit 2
  fi
done

run_preset() {
  local preset="$1"
  echo "== configure: ${preset} =="
  cmake --preset "$preset"
  echo "== build: ${preset} =="
  cmake --build --preset "$preset"
  echo "== test: ${preset} =="
  ctest --preset "$preset" --output-on-failure
}

run_preset dev
run_preset release
run_preset asan
run_preset tsan

echo "PASS: Phase 1 checks currently implemented through M0"

