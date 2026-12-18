#!/usr/bin/env bash
# Builds the exit-trace shim for both kinds of Wine process (64-bit and 32-bit host side).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
out="${1:-$here/build}"
mkdir -p "$out/lib64" "$out/lib32"
cc -O1 -fPIC -shared -o "$out/lib64/exit-trace.so" "$here/exit-trace.c" -ldl
cc -m32 -O1 -fPIC -shared -o "$out/lib32/exit-trace.so" "$here/exit-trace.c" -ldl
ls -la "$out"/lib*/exit-trace.so
