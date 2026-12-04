#!/usr/bin/env bash
set -euo pipefail

mode="${1:---check}"
if ! command -v clang-format >/dev/null 2>&1; then
  echo "BLOCKED: clang-format is not installed" >&2
  exit 2
fi

mapfile -t files < <(git ls-files --cached --others --exclude-standard -- '*.cpp' '*.hpp')
if [[ ${#files[@]} -eq 0 ]]; then
  echo "BLOCKED: no C++ source files found" >&2
  exit 2
fi
if [[ "$mode" == "--write" ]]; then
  clang-format -i "${files[@]}"
elif [[ "$mode" == "--check" ]]; then
  clang-format --dry-run --Werror "${files[@]}"
else
  echo "usage: $0 [--check|--write]" >&2
  exit 64
fi

