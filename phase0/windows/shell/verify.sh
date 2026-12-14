#!/usr/bin/env bash
# Linux preflight, not an Explorer test. Neither path enumerates a real desktop.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
flags=(-std=c++17 -Wall -Wextra -Werror -Wconversion -Wshadow -Wsign-conversion)
mode="${1:-}"
case "$mode" in
    ''|--cross|--sanitize) ;;
    *) echo "usage: bash verify.sh [--cross|--sanitize]" >&2; exit 2 ;;
esac

binary=build/desktop-alive-shell
native=(-O2)
if [[ "$mode" == --sanitize ]]; then
    native=(-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -D_GLIBCXX_ASSERTIONS)
    export ASAN_OPTIONS="${ASAN_OPTIONS:-halt_on_error=1}" UBSAN_OPTIONS=halt_on_error=1
    binary=build/desktop-alive-shell-san
fi
"${CXX:-c++}" "${flags[@]}" -Wpedantic "${native[@]}" probe.cpp self_test.cpp -o "$binary"

# The exact output contract prevents accidentally leaking names or arguments.
output=$("$binary" --self-test 2>&1) || { echo "$output" >&2; exit 1; }
echo "$output"
[[ "$output" == 'SYNTHETIC total=8 files=4 folders=1 shortcuts=0 virtual=2 unknown=1 blocked=6 retained=2
SELF_TEST PASS inventory,shortcuts,virtual,rename,replacement,aliases,metadata,observer_loss,explorer_restart,stale,replay,exactly_once' ]]
usage='desktop-alive-shell --self-test | --inventory'
[[ "$("$binary" 2>&1)" == "$usage" ]]
[[ "$("$binary" --help 2>&1)" == "$usage" ]]
code=0
error=$("$binary" --inventory 2>&1) || code=$?
[[ "$code" == 3 && "$error" == 'INVENTORY UNAVAILABLE: requires interactive Windows Explorer.' ]]
code=0
error=$("$binary" --inventory 'private-argument' 2>&1) || code=$?
[[ "$code" == 2 && "$error" == "$usage" ]]
echo 'CLI PASS help,explicit_opt_in,unsupported_host,redacted_output'

if [[ "$mode" == --cross ]]; then
    exe=build/desktop-alive-shell.exe
    "${ZIG:-zig}" c++ -target x86_64-windows-gnu "${flags[@]}" -O2 -s \
        probe.cpp self_test.cpp windows.cpp -lole32 -loleaut32 -lshell32 -luser32 -luuid -o "$exe"
    file "$exe"
    objdump -p "$exe" >build/imports.txt
    for symbol in GetShellWindow CoCreateInstance SHGetIDListFromObject ILGetSize GetFileInformationByHandleEx; do
        grep -qw "$symbol" build/imports.txt
    done
    if grep -Eq 'ShellExecute|CreateProcess|WinExec|SetFileInformationByHandle|DeleteFile|MoveFile' build/imports.txt; then
        echo 'Unexpected launch or mutation import.' >&2
        exit 1
    fi
    echo 'CROSS PASS x64 link and import checks only; Windows not run'
fi
