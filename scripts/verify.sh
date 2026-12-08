#!/usr/bin/env bash
set -euo pipefail

usage() {
  echo "usage: $0 --all | --phase 1" >&2
}

label=""
if [[ $# -eq 1 && "$1" == "--all" ]]; then
  label="full verification"
elif [[ $# -eq 2 && "$1" == "--phase" && "$2" == "1" ]]; then
  label="bootstrap verification"
else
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

echo "PASS: ${label}"
