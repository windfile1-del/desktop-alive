"""Create the renderer-neutral Phase 0 scene and resident trajectories."""
from pathlib import Path
import csv

ROOT = Path(__file__).resolve().parent / "godot"
with (ROOT / "scene.csv").open("w", newline="", encoding="ascii") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(("name", "x", "y", "z", "sx", "sy", "sz", "color"))
    w.writerows([
        ("island_west", -4.5,-.6,0,8,1.2,9,"567950"),
        ("island_east", 4.5,-.6,0,8,1.2,9,"648258"),
        ("bridge",0,.125,0,2,.25,2.1,"c6925f"),
        ("workshop",-4.3,1,-2.8,2.5,2,1.8,"dc846e"),
        ("library",4.3,1,-2.8,2.5,2,1.8,"8daac3"),
        ("water",0,-1.7,0,30,.1,22,"426077"),
    ])
with (ROOT / "residents.csv").open("w", newline="", encoding="ascii") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(("id", "phase", "home_x", "home_z"))
    for i in range(50):
        w.writerow((i+1, (i*37)%120, -4.5 + 2*(i%10)/2, 1.6 + .42*(i//10)))

with (ROOT / "route.csv").open("w", newline="", encoding="ascii") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(("x", "z", "leg_ticks"))
    w.writerows(((-5,-.72,52),(5,-.72,8),(5,.72,52),(-5,.72,8)))
