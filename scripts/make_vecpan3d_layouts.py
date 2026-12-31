#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Writes the three-dimensional speaker layouts of VecPan3D into layouts/vecpan3d/.

Sources of the positions (see layouts/vecpan3d/README.md):
  - Atmos, 22.2, cube, Lebedev and the domes: computed here.
  - T-designs and spherical coverings: read from saf_utility_loudspeaker_presets.c of the Spatial Audio Framework
    (ISC licence). Pass its path as the first argument to write them again; without it they are left as they are.
  - "60 channels symmetric": the author's own layout, read from the SPARTA JSON file next to the XML files.
"""
import json
import math
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "layouts" / "vecpan3d"
RADIUS = 5.0


def write(filename, name, order, speakers, comment, menu=None):
    """speakers: (azimuth, elevation, label, excluded); azimuth counter-clockwise from the front."""
    menu_attr = f' menu="{menu}"' if menu else ""
    lines = ['<?xml version="1.0" encoding="UTF-8"?>', "",
             f'<VecPan3DSpeakers version="1" count="{len(speakers)}" name="{name}" order="{order}"{menu_attr}>',
             f"  <!-- {comment} -->"]
    for index, (az, el, label, excluded) in enumerate(speakers, 1):
        a, e = math.radians(az), math.radians(el)
        r = RADIUS / 2 if label.startswith("LFE") else RADIUS  # an LFE is not panned to: out of the way, as in the flat layouts
        xyz = (-r * math.cos(e) * math.sin(a), r * math.cos(e) * math.cos(a), r * math.sin(e))
        x, y, z = (f"{0.0 if abs(v) < 5e-4 else v:7.3f}" for v in xyz)
        attributes = f' index="{index:2d}" x="{x}" y="{y}" z="{z}"'
        if label:
            attributes += f' label="{label}"'
        if excluded is not None:
            attributes += f' excluded="{int(excluded)}"'
        lines.append(f"  <Speaker{attributes}/>")
    lines.append("</VecPan3DSpeakers>")
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / f"{filename}.xml").write_text("\n".join(lines) + "\n", encoding="utf-8")


def atmos():
    bed = {"L": (30, 0), "R": (-30, 0), "C": (0, 0), "LFE": (0, 0), "Lss": (90, 0), "Rss": (-90, 0),
           "Lrs": (135, 0), "Rrs": (-135, 0), "Ls": (110, 0), "Rs": (-110, 0), "Lw": (60, 0), "Rw": (-60, 0),
           "Ltf": (45, 45), "Rtf": (-45, 45), "Ltm": (90, 45), "Rtm": (-90, 45), "Ltr": (135, 45), "Rtr": (-135, 45)}
    layouts = {"5.1.2": "L R C LFE Ls Rs Ltm Rtm", "5.1.4": "L R C LFE Ls Rs Ltf Rtf Ltr Rtr",
               "7.1.2": "L R C LFE Lss Rss Lrs Rrs Ltm Rtm", "7.1.4": "L R C LFE Lss Rss Lrs Rrs Ltf Rtf Ltr Rtr",
               "9.1.4": "L R C LFE Lss Rss Lrs Rrs Lw Rw Ltf Rtf Ltr Rtr",
               "9.1.6": "L R C LFE Lss Rss Lrs Rrs Lw Rw Ltf Rtf Ltm Rtm Ltr Rtr"}
    for order, (title, labels) in enumerate(layouts.items(), 10):
        speakers = [(*bed[label], label, label == "LFE") for label in labels.split()]
        write(f"Atmos-{title}", f"Atmos {title}", order, speakers,
              f"Dolby Atmos {title} on a sphere of {RADIUS:g} m; the top speakers 45 degrees up; the LFE is excluded")


def itu_22_2():
    directions = [(45, 0), (-45, 0), (0, 0), (30, -30), (110, 0), (-110, 0), (22.5, 0), (-22.5, 0), (180, 0), (-30, -30),
                  (90, 0), (-90, 0), (45, 30), (-45, 30), (0, 30), (0, 90), (110, 30), (-110, 30), (90, 30), (-90, 30),
                  (180, 30), (0, -15), (45, -15), (-45, -15)]
    labels = "FL FR FC LFE1 BL BR FLc FRc BC LFE2 SiL SiR TpFL TpFR TpFC TpC TpBL TpBR TpSiL TpSiR TpBC BtFC BtFL BtFR".split()
    write("22.2", "22.2", 20, [(az, el, label, label.startswith("LFE")) for (az, el), label in zip(directions, labels)],
          "22.2 (ITU-R BS.2051 system H) on a sphere; the two LFE channels are excluded")


def cube():
    el = math.degrees(math.atan(1.0 / math.sqrt(2.0)))
    write("Cube", "Cube", 8, [(az, e, "", None) for e in (-el, el) for az in (45, -45, -135, 135)],
          "A cube: the lower four, then the upper four, each clockwise from the front left")


def lebedev26():
    def angles(x, y, z):
        r = math.sqrt(x * x + y * y + z * z)
        return (math.degrees(math.atan2(-x, y)) if x or y else 0.0, math.degrees(math.asin(z / r)), "", None)

    points = []
    for count in (1, 2, 3):  # axes (6), edge middles (12), corners (8)
        points += [(x, y, z) for z in (1, 0, -1) for y in (1, 0, -1) for x in (-1, 0, 1)
                   if abs(x) + abs(y) + abs(z) == count]
    write("Lebedev-26", "Lebedev 26", 26, [angles(*p) for p in points],
          "Lebedev grid of 26 points: the 6 axes, the 12 edge middles and the 8 corners of a cube")


def domes():
    rings = {16: [(8, 0), (5, 35), (3, 65)],
             20: [(10, 0), (6, 30), (3, 60), (1, 90)],
             24: [(12, 0), (8, 30), (4, 60)],
             32: [(14, 0), (11, 28), (6, 55), (1, 90)],
             64: [(24, 0), (20, 24), (12, 46), (7, 68), (1, 90)]}
    for total, dome in rings.items():
        speakers = [((-360.0 * k / count + 180.0) % 360.0 - 180.0, el, "", None) for count, el in dome for k in range(count)]
        assert len(speakers) == total
        shape = ", ".join(f"{count} at {el} degrees" for count, el in dome)
        write(f"Dome-{total}", f"Dome {total}", total, speakers,
              f"A dome of rings: {shape}; each ring clockwise from the front", menu="Domes")


def saf(path):
    text = pathlib.Path(path).read_text()

    def table(name):
        match = re.search(rf"const float {name}\[(\d+)\]\[2\]\s*=\s*\{{(.*?)\}};", text, re.S)
        values = [float(v) for v in re.findall(r"(-?\d+(?:\.\d+)?(?:e-?\d+)?)f", match.group(2))]
        assert len(values) == 2 * int(match.group(1)), name
        return [(values[i], values[i + 1], "", None) for i in range(0, len(values), 2)]

    for degree in (2, 3, 4, 6, 8, 9, 10):
        points = table(f"__Tdesign_degree_{degree}_dirs_deg")
        write(f"T-design-{len(points):02d}", f"T-design {len(points)} (degree {degree})", len(points), points,
              f"Spherical t-design of degree {degree}, from the Spatial Audio Framework (ISC licence)", menu="T-designs")
    for count in range(9, 65):
        points = table(f"__SphCovering_{count}_dirs_deg")
        write(f"Covering-{count:02d}", f"Covering {count}", count, points,
              f"Spherical covering of {count} points, from the Spatial Audio Framework (ISC licence)", menu="Spherical coverings")


def own_60():
    elements = json.loads((OUT / "60 channels symmetric.json").read_text())["GenericLayout"]["Elements"]
    speakers = sorted((e for e in elements if not e["IsImaginary"]), key=lambda e: e["Channel"])
    assert [e["Channel"] for e in speakers] == list(range(1, len(speakers) + 1))
    write("60-channels-symmetric", "60 channels symmetric", 60,
          [(round(e["Azimuth"], 3), round(e["Elevation"], 3), "", None) for e in speakers],
          "Trond Lossius' 60 channel layout, from the SPARTA JSON file of the same name")


if __name__ == "__main__":
    atmos()
    itu_22_2()
    cube()
    lebedev26()
    domes()
    own_60()
    if len(sys.argv) > 1:
        saf(sys.argv[1])
