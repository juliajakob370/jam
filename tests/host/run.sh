#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
out=$(mktemp)
g++ -std=c++17 -Wall -Wextra -o "$out" test_logic.cpp ../../src/config.cpp ../../src/overlay.cpp
"$out"
rm -f "$out"
