#!/usr/bin/env bash
set -euo pipefail

# Запускать из каталога testing-c-coursework в Ubuntu WSL.
out="$PWD/artifacts/ai-assisted/3.2.5"
gcc_build="$(mktemp -d /tmp/unishop-325-gcc-XXXXXX)"
clang_build="$(mktemp -d /tmp/unishop-325-clang-XXXXXX)"

CFLAGS='-Wall -Wextra -Wpedantic -Wconversion -Wshadow' \
  cmake -S . -B "$gcc_build" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=gcc \
  2>&1 | tee "$out/validation-gcc-configure.txt"
cmake --build "$gcc_build" --verbose 2>&1 | tee "$out/validation-gcc-build.txt"

cppcheck --enable=warning,style,performance,portability --inconclusive \
  --error-exitcode=1 -Iinclude src 2>&1 | tee "$out/validation-cppcheck.txt"

scan-build -o "$out/validation-scan-html" \
  cmake -S . -B "$clang_build" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  2>&1 | tee "$out/validation-scan-configure.txt"
scan-build --status-bugs -o "$out/validation-scan-html" \
  cmake --build "$clang_build" --verbose 2>&1 | tee "$out/validation-scan-build.txt"
