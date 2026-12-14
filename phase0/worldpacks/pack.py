#!/usr/bin/env python3
"""Validate a closed JSON world and lower it to a data-only, renderer-neutral DAWP/1."""
import argparse
import json
from pathlib import Path
import re

MAX_BYTES, MAX_BOXES = 8192, 96
PALETTE = ("sky", "horizon", "water", "west", "east")
# Anchors are in centimetres, Y up. Keep all additions outside the playable islands.
SLOTS = {"west": (-1005, 365), "east": (985, -150), "front": (-160, 565), "far": (625, -565)}


def require(value, message):
    if not value:
        raise ValueError(message)


def fields(obj, names):
    require(type(obj) is dict and set(obj) == set(names), f"expected fields: {', '.join(names)}")


def unique(pairs):
    obj = dict(pairs)
    require(len(pairs) == len(obj), "duplicate JSON key")
    return obj


def text(value, pattern, field):
    require(type(value) is str and re.fullmatch(pattern, value), f"invalid {field}")
    return value


def color(value):
    return text(value, "[0-9A-F]{6}", "RGB")


def reject_number(_):
    raise ValueError("numeric values are not part of DAWP/1")


def landmark(model, paint, signal, box):
    # These are built-in shapes, never code or paths supplied by a pack.
    cream, slate, bronze, surf = "F8DCAC", "293F52", "9C603F", "70B8B1"
    if model == "beacon":
        # Breakwater, banded tower, gallery, lit lens, copper cap and pennant.
        box(0, -142, 0, 186, 50, 172, "455866")
        box(0, -105, 0, 152, 24, 140, "79817B")
        box(0, -82, 0, 118, 22, 114, slate)
        for i in range(4):
            width = 98 - 6*i
            box(0, -48+46*i, 0, width, 46, width, paint if i % 2 else cream)
        box(0, 119, 0, 122, 14, 115, slate)
        box(0, 158, 0, 74, 64, 74, *signal)
        for dx in (-37, 37):
            for dz in (-37, 37):
                box(dx, 158, dz, 7, 64, 7, slate)
        box(0, 196, 0, 110, 12, 106, bronze)
        box(0, 207, 0, 74, 10, 70, paint)
        box(0, 232, 0, 6, 40, 6, slate)
        box(-32, 241, 0, 60, 18, 6, *signal)
        for i in range(3):
            box(0, -163, 107+20*i, 90-21*i, 3, 8, *signal)
    elif model == "ferry":
        # Pocket steamer: narrow stepped prow, cabin glazing, funnel, foam and wake.
        box(0, -148, 0, 269, 36, 104, slate)
        box(0, -118, 0, 295, 26, 112, paint)
        box(0, -100, 0, 298, 10, 115, cream)
        box(3, -68, 0, 189, 54, 83, cream)
        for i in range(5):
            box(-71+i*37, -65, 43, 25, 30, 5, *signal)
        box(100, -64, 0, 9, 29, 63, *signal)
        box(3, -35, 0, 215, 12, 100, slate)
        box(-38, -4, 0, 36, 50, 32, bronze)
        box(-38, 11, 0, 41, 10, 36, paint)
        box(-38, 24, 0, 42, 12, 38, slate)
        box(63, -5, 0, 6, 50, 6, bronze)
        box(42, 11, 0, 38, 16, 6, paint)
        for sign in (-1, 1):
            box(-78, -162, 68*sign, 155, 4, 7, surf)
            box(-166, -162, 83*sign, 78, 4, 5, surf)
        box(-211, -161, 0, 86, 6, 20, "B9DED2")
        box(-274, -162, 0, 22, 4, 9, surf)
    else:  # buoy
        box(0, -151, 0, 84, 30, 84, paint)
        box(0, -130, 0, 76, 12, 76, cream)
        box(0, -80, 0, 24, 88, 24, bronze)
        box(0, -19, 0, 40, 34, 40, *signal)
        box(0, 2, 0, 47, 9, 47, slate)


def compile_pack(raw):
    require(len(raw) <= MAX_BYTES, "manifest exceeds 8192 bytes")
    data = json.loads(raw.decode("utf-8"), object_pairs_hook=unique, parse_constant=reject_number,
                      parse_float=reject_number, parse_int=reject_number)
    fields(data, ("schema", "id", "title", "palette", "landmarks"))
    require(data["schema"] == "desktop-alive.world/1", "unknown schema")
    name = text(data["id"], "[a-z][a-z0-9-]{0,23}", "id")
    title = text(data["title"], "[A-Za-z][A-Za-z0-9 ]{0,17}", "title")
    fields(data["palette"], PALETTE)
    inks = [color(data["palette"][k]) for k in PALETTE]
    items = data["landmarks"]
    require(type(items) is list and 1 <= len(items) <= len(SLOTS), "choose 1 to 4 landmarks")
    boxes, used = [], set()
    for item in items:
        fields(item, ("slot", "model", "paint", "signal"))
        slot, model = item["slot"], item["model"]
        require(type(slot) is str and slot in SLOTS and slot not in used, "unknown or duplicate slot")
        require(model in ("buoy", "beacon", "ferry"), "unknown model")
        require(not (model == "ferry" and slot in ("west", "east")), "ferry needs a berth")
        require(not (model == "beacon" and slot in ("front", "far")), "beacon needs a side pier")
        used.add(slot)
        signal = item["signal"]
        require(type(signal) is list and len(signal) == 2 and signal[0] != signal[1],
                "signal needs distinct roaming and recall colors")
        ox, oz = SLOTS[slot]

        def box(x, y, z, w, h, d, away, home=None):
            x, z = ox+x, oz+z
            # Doubled centimetres keep half-width boundaries exact across runtimes.
            side = 2*abs(x)-w >= 1760
            channel = 2*abs(z)-d >= 930 and (z > 0 or 2*abs(x)-w >= 200)
            require(1 <= min(w, h, d) and max(w, h, d) <= 300 and
                    2*abs(x)+w <= 2240 and 2*abs(z)+d <= 1360 and 2*y-h >= -350 and
                    2*y+h <= (510 if side or z < 0 else 110) and (side or channel),
                    "landmark outside the water band")
            boxes.append((x, y, z, w, h, d, away, home or away))

        landmark(model, color(item["paint"]), [color(c) for c in signal], box)
    require(len(boxes) <= MAX_BOXES, "box budget exceeded")
    lines = [("DAWP", 1, name, title, len(boxes)), ("paint", *inks), *boxes]
    payload = "".join(",".join(map(str, row)) + "\n" for row in lines).encode("ascii")
    require(len(payload) <= MAX_BYTES, "wire budget exceeded")
    return name, payload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--emit", type=Path, metavar="DIRECTORY", help="create a new wp_<id>.daw")
    mode.add_argument("--check", type=Path, metavar="PACKAGE", help="compare bundled data")
    args = parser.parse_args()
    try:
        with args.manifest.open("rb") as src:
            name, raw = compile_pack(src.read(MAX_BYTES+1))
        if args.emit:
            with (args.emit / f"wp_{name}.daw").open("xb") as dst:
                dst.write(raw)
        if args.check:
            with args.check.open("rb") as src:
                require(src.read(MAX_BYTES+1).replace(b"\r\n", b"\n") == raw, "stale data")
        print(f"WORLD_SOURCE PASS id={name} bytes={len(raw)}")
    except (OSError, ValueError, RecursionError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
