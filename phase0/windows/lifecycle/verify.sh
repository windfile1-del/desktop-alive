#!/usr/bin/env bash
# Linux: exercise the same main() + state machine. Add --cross to build Windows PEs.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
flags=(-std=c11 -O2 -Wall -Wextra -Werror -Wconversion)
sources=(main.c policy.c self_test.c)
"${CC:-cc}" "${flags[@]}" -Wpedantic "${sources[@]}" -o build/lifecycle-local
build/lifecycle-local --self-test
build/lifecycle-local --help >/dev/null
expect_exit() {
    local want="$1" rc=0
    shift
    build/lifecycle-local "$@" >/dev/null 2>&1 || rc=$?
    [[ "$rc" == "$want" ]] || { echo "Unexpected exit $rc for $*" >&2; exit 1; }
}
expect_exit 2 --desktop --monitor=-1
expect_exit 2 --inspect --desktop
expect_exit 2 --window --monitor=0
expect_exit 2 --self-test --desktop
expect_exit 3
expect_exit 3 --inspect
expect_exit 3 --desktop
echo 'PASS CLI: invalid arguments rejected; non-Windows host unavailable, not simulated success.'
if [[ $# == 0 ]]; then exit 0; fi
[[ $# == 1 && "$1" == --cross ]] || { echo 'Usage: verify.sh [--cross]' >&2; exit 2; }
export ZIG_GLOBAL_CACHE_DIR="${ZIG_GLOBAL_CACHE_DIR:-$PWD/build/cache}"
export ZIG_LOCAL_CACHE_DIR="${ZIG_LOCAL_CACHE_DIR:-$PWD/build/zig-local}"
zig="${ZIG:-zig}"
"$zig" version
for cpu in x86_64 aarch64; do
    out="build/lifecycle-$cpu.exe"
    "$zig" cc -target "$cpu-windows-gnu" "${flags[@]}" "${sources[@]}" \
        probe.c host.c lifecycle.rc -luser32 -ladvapi32 -ldwmapi -lgdi32 -o "$out"
    file "$out"
    strings "$out" > "$out.strings"
    grep -Fq '>PerMonitorV2<' "$out.strings"
    grep -Fq 'level="asInvoker" uiAccess="false"' "$out.strings"
    grep -Fxq 'GetShellWindow' "$out.strings"
    # Bounded static screen only, not a sandbox or proof of runtime behavior.
    if grep -Ex '(SetParent|SendMessage(Timeout)?[AW]?|PostMessage[AW]?|SendInput|GetAsyncKeyState|SetWindowsHookEx[AW]?|ShellExecute(Ex)?[AW]?|CreateProcess[AW]?|TerminateProcess|SystemParametersInfo[AW]?|SetForegroundWindow|SetWindowLong(Ptr)?[AW]?|SetCursorPos|RegisterHotKey)' "$out.strings"; then
        echo 'Unexpected API found' >&2; exit 1
    fi
    sha256sum "$out"
done
echo 'PASS cross-compile + static screen only. Neither Windows PE was executed.'
