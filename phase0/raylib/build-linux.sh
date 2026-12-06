#!/usr/bin/env bash
# RAYLIB_SDK is the official raylib 5.5 release directory.
set -euo pipefail
here="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
sdk="$(realpath -- "${RAYLIB_SDK:?Set RAYLIB_SDK to the extracted raylib 5.5 SDK}")"
out="${1:-$here/../build/desktop-alive-raylib}"
mkdir -p -- "$(dirname -- "$out")"
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic \
   -I "$sdk/include" "$here/main.c" -L "$sdk/lib" -Wl,-rpath,"$sdk/lib" \
   -lraylib -lm -o "$out"
