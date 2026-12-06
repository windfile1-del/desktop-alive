#!/usr/bin/env bash
# Offscreen graphics smoke: GLFW Null + OSMesa is a test backend, not a product dependency.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
src_archive="$(realpath "${1:?Pass the source archive for the pinned Raylib commit}")"
mesa_dir="$(realpath "${2:?Pass the directory holding libOSMesa.so.8}")"
out="$(realpath -m "${3:-$root/build/software-smoke}")"
test -r "$mesa_dir/libOSMesa.so.8"
mkdir -p -- "$out"
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
tar -xzf "$src_archive" -C "$tmp"
src="$tmp/raylib-c1ab645ca298a2801097931d1079b10ff7eb9df8/src"
cd "$src"
python3 - <<'PY'
from pathlib import Path
def edit(relative, changes):
    f = Path(relative)
    s = f.read_text()
    for old,new in changes:
        if s.count(old)!=1:
            raise ValueError(f"Unexpected source revision: {relative}: {old}")
        s=s.replace(old,new,1)
    f.write_text(s)
edit("rglfw.c",[
    ('#error "Cannot disable Wayland and X11 at the same time"', '/* Test-only GLFW Null. */'),
    ('    #include "external/glfw/src/linux_joystick.c"',
     '\n'.join(f'    #include "external/glfw/src/null_{s}.c"' for s in ('joystick','init','monitor','window'))),
])
edit("external/glfw/src/platform.c",[
    ('    { GLFW_PLATFORM_X11, _glfwConnectX11 },\n#endif',
     '    { GLFW_PLATFORM_X11, _glfwConnectX11 },\n#endif\n    { GLFW_PLATFORM_NULL, _glfwConnectNull },'),
])
edit("platforms/rcore_desktop_glfw.c",[
    ('    int result = glfwInit();','    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);\n    int result = glfwInit();'),
    ('    glfwDefaultWindowHints();                       // Set default windows hints',
     '    glfwDefaultWindowHints();\n    glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_OSMESA_CONTEXT_API);'),
])
PY
objects=()
for mod in rcore rshapes rtextures rtext rmodels utils raudio rglfw; do
    gcc -std=gnu99 -O2 -DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 -I external/glfw/include \
        -c "$mod.c" -o "$tmp/$mod.o"
    objects+=("$tmp/$mod.o")
done
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -I . "$root/raylib/main.c" "${objects[@]}" \
    -ldl -lpthread -lm -o "$tmp/smoke"
export MESA_SHADER_CACHE_DISABLE=true
export LD_LIBRARY_PATH="$mesa_dir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
for n in 3 30 50; do
    mkdir -p "$out/$n"
    (cd "$out/$n"; timeout 30 "$tmp/smoke" --fixture "$root/godot" --graphics-smoke --residents="$n")
done

mkdir -p "$out/village"
(cd "$out/village"; timeout 30 "$tmp/smoke" --fixture "$root/godot" --village-gallery)
