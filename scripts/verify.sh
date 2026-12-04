#!/usr/bin/env bash
set -euo pipefail

usage() {
  echo "usage: $0 --milestone {M0|M1|M2|M3|M4|M8|M9|M10} | --phase 1" >&2
}

requested=""
if [[ $# -eq 2 && "$1" == "--milestone" ]]; then
  requested="$2"
elif [[ $# -eq 2 && "$1" == "--phase" && "$2" == "1" ]]; then
  requested="M0"
else
  usage
  exit 64
fi

if [[ "$requested" != "M0" && "$requested" != "M1" && "$requested" != "M2" &&
      "$requested" != "M3" && "$requested" != "M4" ]]; then
  if [[ "$requested" != "M8" && "$requested" != "M9" && "$requested" != "M10" ]]; then
    echo "BLOCKED: ${requested} has not yet reached its verification gate." >&2
    exit 2
  fi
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

echo "PASS: ${requested} checks"
