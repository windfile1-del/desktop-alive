"""Portable authoring tests; no Godot, display, compiler, network or added dependencies."""
import itertools
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

from pack import compile_pack, MAX_BYTES, SLOTS

HERE = Path(__file__).resolve().parent
SOURCE = HERE / "signal-bay.json"
BUNDLED = HERE.parent / "godot/worlds/wp_signal-bay.daw"


class WorldPack(unittest.TestCase):
    def setUp(self):
        self.world = json.loads(SOURCE.read_bytes())

    def test_example(self):
        name, raw = compile_pack(SOURCE.read_bytes())
        self.assertEqual(name, "signal-bay")
        self.assertEqual(raw, BUNDLED.read_bytes().replace(b"\r\n", b"\n"))
        self.assertEqual(raw.splitlines()[0], b"DAWP,1,signal-bay,Signal Bay,67")
        self.assertEqual(len(raw.splitlines()), 69)
        self.assertEqual(sum(row.split(b",")[-2] != row.split(b",")[-1]
                             for row in raw.splitlines()[2:]), 17)

    def test_all_layouts(self):
        variants = [(None, "buoy", "beacon") if key in ("west", "east") else (None, "buoy", "ferry")
                    for key in SLOTS]
        accepted = 0
        for choice in itertools.product(*variants):
            if not any(choice):
                continue
            self.world["landmarks"] = [
                dict(slot=k, model=m, paint="BC5240", signal=["A1BEC2", "00A978"])
                for k, m in zip(SLOTS, choice) if m]
            _, raw = compile_pack(json.dumps(self.world).encode())
            self.assertLessEqual(len(raw), MAX_BYTES)
            accepted += 1
        self.assertEqual(accepted, 80)

    def test_bad_source(self):
        items = self.world["landmarks"]
        cases = [
            {"schema": "desktop-alive.world/2"}, {"script": "ignored"}, {"palette": {}},
            {"title": "not\na title"}, {"id": "with/slash"}, {"landmarks": []},
            {"landmarks": [items[0], items[0]]}, {"landmarks": items*2}, {"landmarks": [{}]},
        ]
        for k, v in [("model", "script"), ("model", "ferry"), ("slot", "unknown"), ("slot", []),
                     ("target", "other"), ("signal", ["ABCDEF"]*2), ("signal", ["AB", "123456"]),
                     ("paint", "abc123")]:
            cases.append({"landmarks": [dict(items[0], **{k: v})]})
        inputs = [json.dumps(dict(self.world, **patch)).encode() for patch in cases]
        raw = SOURCE.read_bytes()
        inputs += [b"\xff", raw + b" "*MAX_BYTES, raw + b"{}", raw.replace(b'"sky":', b'"sky":null,"sky":'),
                   raw.replace(b'"west":', b'"west":NaN,"west":'), raw.replace(b'"id":', b'"id":1,"id":')]
        for bad in inputs:
            with self.subTest(bad=bad[:140]), self.assertRaises(ValueError):
                compile_pack(bad)

    def test_cli_creates_only_new_data(self):
        with TemporaryDirectory() as tmp:
            args = [sys.executable, HERE / "pack.py", SOURCE, "--emit", tmp]
            subprocess.run(args, check=True, capture_output=True)
            target = Path(tmp) / BUNDLED.name
            self.assertEqual(target.read_bytes(), BUNDLED.read_bytes().replace(b"\r\n", b"\n"))
            target.write_bytes(b"keep")
            self.assertEqual(subprocess.run(args, capture_output=True).returncode, 2)
            self.assertEqual(target.read_bytes(), b"keep")


if __name__ == "__main__":
    unittest.main()
