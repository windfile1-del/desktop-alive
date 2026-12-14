#!/usr/bin/env python3
"""Check source, isolated Godot package and Raylib against identical Phase 0 cases."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def run(command, cwd, expected=0, marker=None, timeout=40):
    result = subprocess.run(command, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            timeout=timeout, text=True, errors="replace")
    output = result.stdout
    if (result.returncode != expected or (marker and not re.search(marker, output))
            or (expected != 0 and "PASS" in output) or "SCRIPT ERROR" in output):
        raise RuntimeError(f"{command}: expected {expected} / {marker}, got {result.returncode}\n{output}")


def check_tiers(commands, directory):
    bad = [
        ["--residents=31"], ["--residents=03"], ["--residents="], ["--residents=3junk"],
        ["--residents", "3"], ["--residents=30", "--residents=50"],
        ["--residents=3", "--residents=3"], ["--self-test"], ["--unknown"],
    ]
    for label, command in commands.items():
        for n in [None, 3, 30, 50]:
            args = [] if n is None else [f"--residents={n}"]
            run(command + args, directory, marker=rf"\bPASS residents={n or 3}\b")
        for args in bad:
            run(command + args, directory, 2, "Invalid argument:")
        print(f"{label} PASS tiers=default,3,30,50 rejected_arguments={len(bad)}", flush=True)


def check_csv(commands, directory, source):
    for path in source.glob("*.csv"):
        path.write_bytes(path.read_bytes().replace(b"\r\n", b"\n"))
        hidden = path.rename(path.with_suffix(".missing"))
        for command in commands.values():
            run(command + ["--residents=50"], directory, 2, "Invalid fixture:")
        hidden.rename(path)
    bad = [
        ("residents", b"id,phase", b"name,phase"), ("residents", b"50,13,", b"49,13,"),
        ("residents", b"2,37,", b"2,120,"), ("residents", b"2,37,", b"2,-1,"),
        ("residents", b"2,37,", b"2,3.7,"), ("residents", b"2,37,", b"2,,"),
        ("residents", b"1,0,-4.5,1.6", b"1,0,-4.5,1.6,extra"),
        ("residents", b"1,0,-4.5,1.6", b"1,0,-4.5"),
        ("residents", b"1,0,-4.5,1.6", b"1,0,-4.5,1.6x"),
        ("residents", b"1,0,-4.5,1.6", b"1,0,-4.5,1.6\x00other"),
        ("route", b"0.72,52", b"0.72,51"), ("route", b"0.72,52", b"0.72,0"),
        ("route", b"0.72,52", b"0.72,5200000000000000"),
        ("route", b"-0.72,52", b"NaN,52"), ("route", b"-0.72,52", b"-0.72,52,0"),
        ("route", b"-5,0.72,8\n", b""), ("route", b"-5,0.72,8\n", b"-5,0.72,8\n\n"),
        ("scene", b"island_east", b"island_west"), ("scene", b"567950", b"56795"),
        ("scene", b"567950", b"56795g"), ("scene", b"567950", b"5679500"),
        ("scene", b"8,1.2,9", b"8,0,9"), ("scene", b"8,1.2,9", b"8,inf,9"),
        ("scene", b"8,1.2,9", b"8,1e999,9"), ("scene", b"8,1.2,9", b"8," + b"1"*256 + b",9"),
    ]
    for stem, old, new in bad:
        path = source / (stem + ".csv")
        original = path.read_bytes()
        if old not in original:
            raise RuntimeError(f"Mutation no longer matches: {stem} {old!r}")
        path.write_bytes(original.replace(old, new, 1))
        try:
            for command in commands.values():
                # A duplicate at row 50 must also fail for smaller tiers.
                run(command + ["--residents=3"], directory, 2, "Invalid fixture:")
                if old == b"50,13,":
                    run(command + ["--residents=50"], directory, 2, "Invalid fixture:")
        except RuntimeError as exc:
            raise RuntimeError(f"{stem}: {old!r} -> {new!r}") from exc
        path.write_bytes(original)
    for path in source.glob("*.csv"):
        path.write_bytes(path.read_bytes().rstrip(b"\n").replace(b"\n", b"\r\n"))
    for label, command in commands.items():
        run(command + ["--residents=50"], directory, marker=r"\bPASS residents=50\b")
        print(f"{label} PASS rejected_csv={len(bad)} missing_csv=3 crlf_no_final_lf=ok", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--godot", default="godot")
    parser.add_argument("--raylib", type=Path, default=ROOT / "build/desktop-alive-raylib")
    parser.add_argument("--release", action="store_true", help="Also test Linux export template")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="desktop-alive-fixture-") as tmp:
        source = Path(tmp) / "source"
        isolated = Path(tmp) / "isolated"
        isolated.mkdir()
        shutil.copytree(ROOT / "godot", source, ignore=shutil.ignore_patterns(".godot"))
        editor = [args.godot, "--headless", "--path", source]
        commands = {
            "raylib": [args.raylib.resolve(), "--fixture", source, "--self-test"],
            "godot": editor + ["--", "--self-test"],
        }
        check_tiers(commands, isolated)
        run(editor + ["--import"], isolated, timeout=120)
        pck = isolated / "scene.pck"
        run(editor + ["--export-pack", "Linux", pck], isolated, timeout=120)
        packaged = {"pck": [args.godot, "--headless", "--main-pack", pck, "--", "--self-test"]}
        if args.release:
            exe = isolated / "release.x86_64"
            run(editor + ["--export-release", "Linux", exe], isolated, timeout=120)
            packaged["release"] = [exe, "--headless", "--", "--self-test"]
        # Hide the source tree before launching the isolated package, not just change cwd.
        hidden = source.rename(Path(tmp) / "not-the-project")
        check_tiers(packaged, isolated)
        hidden.rename(source)
        check_csv(commands, isolated, source)


if __name__ == "__main__":
    main()
