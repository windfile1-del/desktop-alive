#!/usr/bin/env python3
"""Check source, isolated Godot package and Raylib against identical Phase 0 cases."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def run(command, cwd, expected=0, marker=None, timeout=40):
    result = subprocess.run(command, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            timeout=timeout, text=True, errors="replace")
    output = result.stdout
    if (result.returncode != expected or (marker and not re.search(marker, output))
            or (expected != 0 and "PASS" in output) or "SCRIPT ERROR" in output or "ERROR:" in output):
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


def make_alternate(source):
    # Compile a second pack in the temporary project: neither renderer should
    # special-case Signal Bay, and the export must contain both data files.
    world = json.loads((ROOT / "worldpacks/signal-bay.json").read_bytes())
    world.update(id="quiet-bay", title="Quiet Bay", landmarks=[world["landmarks"][-1]])
    alternate = source.parent / "quiet-bay.json"
    alternate.write_text(json.dumps(world))
    run([sys.executable, ROOT / "worldpacks/pack.py", alternate, "--emit", source / "worlds"],
        source.parent, marker="WORLD_SOURCE PASS id=quiet-bay")


def check_worlds(commands, directory):
    for label, command in commands.items():
        for n in [3, 30, 50]:
            run(command + ["--world=signal-bay", f"--residents={n}"], directory,
                marker=rf"(?s)WORLD_PACK version=1 id=signal-bay boxes=67 signals=17\b.*\bPASS residents={n}\b")
        run(command + ["--world=quiet-bay"], directory,
            marker=r"(?s)WORLD_PACK version=1 id=quiet-bay boxes=5 signals=1\b.*\bPASS residents=3\b")
        for name in ["", "no-such-world", "a/b", "A"*25]:
            run(command + ["--world=" + name], directory, 2, "Invalid world pack")
        run(command + ["--world=quiet-bay", "--world=signal-bay"], directory, 2, "Invalid argument:")
        print(f"{label} PASS world=signal-bay tiers=3,30,50 alternate=quiet-bay rejected_options=5", flush=True)


def check_bad_worlds(commands, directory, source):
    path = source / "worlds/wp_test.daw"
    header = b"DAWP,1,test,Test,1\npaint,001122,223344,334455,445566,556677\n"
    row = b"100,-100,550,35,30,55,123456,ABCDEF\n"
    good = header + row
    # Prove the exact path and ID resolve first. Otherwise a missing file would
    # make every mutation look like a rejection by the actual parser.
    valid = r"(?s)id=test boxes=1 signals=1\b.*PASS residents=3\b"
    path.write_bytes(good)
    for label, command in commands.items():
        run(command + ["--world=test"], directory, marker=valid)
        print(f"{label} PASS before_mutations={path.name} boxes=1 signals=1", flush=True)
    cases = [
        b"", good + row, good + b"\n", good + b"x"*8192,
        good.replace(b"DAWP,1", b"DAWP,2"), good.replace(b"test,", b"other,"),
        header.replace(b"Test,1", b"Test,97") + row*97, good.replace(b"Test,1", b"Test,01"),
        good.replace(b"Test,", b"Test\x00,"), good.replace(b"paint,", b"extra,"),
        good.replace(b"001122", b"00112G"), good.replace(b"35,", b"35.0,"),
        good.replace(b"35,", b"0,"), good.replace(b"35,", b"301,"),
        good.replace(b"550,", b"0,"), good.replace(b"550,", b"685,"),
        good.replace(b"-100,", b"100,"), good.replace(b"-100,", b"-170,"),
        good.replace(b"100,-100,550", b"0,-100,-550"), good.replace(b"100,-100", b"-0,-100"),
        good.replace(b"ABCDEF", b"123456"), good.replace(b"ABCDEF", b"ABCDEF,extra"),
    ]
    for i, data in enumerate(cases):
        path.write_bytes(data)
        for command in commands.values():
            try:
                run(command + ["--world=test"], directory, 2, "Invalid world pack")
            except RuntimeError as exc:
                raise RuntimeError(f"world mutation #{i}") from exc
    for label, command in commands.items():
        run(command, directory, marker=r"PASS residents=3\b")  # Unselected worlds stay inert.
        path.write_bytes(good.rstrip(b"\n").replace(b"\n", b"\r\n"))
        run(command + ["--world=test"], directory, marker=valid)
        path.write_bytes(cases[-1])
        print(f"{label} PASS rejected_packages={len(cases)} unselected=inert crlf=ok", flush=True)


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
        if sys.platform.startswith("linux"):
            # Never rely on a writable user profile. Keep only the installed
            # export templates visible to the editor when testing a release.
            prior = Path(os.getenv("XDG_DATA_HOME") or Path.home() / ".local/share")
            templates = prior / "godot/export_templates"
            for key in ("XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME"):
                location = Path(tmp) / key
                location.mkdir()
                os.environ[key] = str(location)
            if args.release and templates.is_dir():
                target = Path(tmp) / "XDG_DATA_HOME/godot/export_templates"
                target.parent.mkdir()
                target.symlink_to(templates.resolve(), target_is_directory=True)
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
        make_alternate(source)
        check_worlds(commands, isolated)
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
        check_worlds(packaged, isolated)
        hidden.rename(source)
        check_bad_worlds(commands, isolated, source)
        check_csv(commands, isolated, source)


if __name__ == "__main__":
    main()
