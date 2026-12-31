#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Generates the microphone setups for ViMiC in "layouts/microphones/" (ViMiC speaker XML files with a yaw and a pattern per microphone).

Run from anywhere:  python3 scripts/make_microphone_setups.py

Conventions (same as the plugin): metres, +y is front, +x is right, the listener (the middle of the array) is at the origin. The yaw of a
microphone is the direction of its axis in degrees, counter-clockwise from the front (positive = to the left); the pattern is the ratio a of
the directivity (a + (1 - a) cos(angle))^w: 1 omni, 0.7 subcardioid, 0.5 cardioid, 0.33 supercardioid, 0.3 hypercardioid, 0 figure-8.
A microphone may also have a height z in metres above the floor (default 1.5, the listener's ear height), a pitch (the elevation of its
axis in degrees, positive upwards, default 0) and be excluded from the panning (a LFE channel); those attributes are written only when a setup uses them.
The output format is the plugin's own "Export microphones" format (3 decimals, padded).
"""
import math
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "layouts" / "microphones"
OMNI, CARDIOID, SUPER, EIGHT = 1.0, 0.5, 1.0 / 3.0, 0.0
EAR_HEIGHT = 1.5   # the default height of sources and microphones


def number(v):
    text = f"{v:.3f}"
    if text == "-0.000":
        text = "0.000"
    return text.rjust(7)


def azimuth_position(azimuth_deg, radius):
    """A point at an azimuth (counter-clockwise from the front, like yaws) and a distance."""
    a = math.radians(azimuth_deg)
    return -radius * math.sin(a), radius * math.cos(a)


def ring(azimuths, radius, pattern):
    """Microphones on a circle, pointing outwards (yaw = azimuth)."""
    return [(*azimuth_position(a, radius), a, pattern) for a in azimuths]


def dome(layers, radius, pattern):
    """Microphones on a sphere of `radius` around the listener's head, pointing outwards. `layers` = (azimuth, elevation, excluded) with the elevation in degrees;
    the position follows the direction, the yaw is the azimuth and the pitch the elevation. An excluded one (LFE) sits at the head."""
    mics = []
    for azimuth, elevation, excluded in layers:
        r = 0.0 if excluded else radius
        x, y = azimuth_position(azimuth, r * math.cos(math.radians(elevation)))
        mics.append((x, y, azimuth, pattern, EAR_HEIGHT + r * math.sin(math.radians(elevation)), elevation, excluded))
    return mics


def write(name, title, description, mics, labels=(), order=50):
    lines = ['<?xml version="1.0" encoding="UTF-8"?>', ""]
    lines.append(f'<ViMiCSpeakers version="1" count="{len(mics)}" name="{title}" order="{order}">')
    lines.append(f"  <!-- {title}: {description} -->")
    three_d = any(len(m) > 4 for m in mics)
    for i, m in enumerate(mics, start=1):
        x, y, yaw, pattern = m[:4]
        z, pitch, excluded = (m[4:] + (EAR_HEIGHT, 0.0, False)[len(m) - 4:]) if three_d else (None, None, None)
        extra = f' z="{number(z)}" pitch="{number(pitch)}"' if three_d else ""
        flag = f' excluded="{1 if excluded else 0}"' if any(len(q) > 6 and q[6] for q in mics) else ""
        label = f' label="{labels[i - 1]}"' if labels else ""
        lines.append(f'  <Speaker index="{str(i).rjust(2)}" x="{number(x)}" y="{number(y)}"{extra} yaw="{number(yaw)}" pattern="{pattern:.3f}"{label}{flag}/>')
    lines.append("</ViMiCSpeakers>")
    (OUT / f"{name}.xml").write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    OUT.mkdir(exist_ok=True)

    write("Stereo-AB", "Stereo AB", "two omnis 2 m apart, both pointing to the front",
          [(-1.0, 0.0, 0.0, OMNI), (1.0, 0.0, 0.0, OMNI)], labels=["L", "R"], order=13)
    write("Stereo-XY", "Stereo XY", "two coincident cardioids at +-45 degrees",
          [(0.0, 0.0, 45.0, CARDIOID), (0.0, 0.0, -45.0, CARDIOID)], labels=["L", "R"], order=11)
    write("Stereo-ORTF", "Stereo ORTF", "two cardioids 17 cm apart at +-55 degrees",
          [(-0.085, 0.0, 55.0, CARDIOID), (0.085, 0.0, -55.0, CARDIOID)], labels=["L", "R"], order=10)
    write("Stereo-NOS", "Stereo NOS", "two cardioids 30 cm apart at +-45 degrees",
          [(-0.15, 0.0, 45.0, CARDIOID), (0.15, 0.0, -45.0, CARDIOID)], labels=["L", "R"], order=12)
    write("Decca-tree", "Decca tree", "three omnis: left and right 2 m apart, the centre one 1.2 m in front of them",
          [(-1.0, 0.0, 0.0, OMNI), (0.0, 1.2, 0.0, OMNI), (1.0, 0.0, 0.0, OMNI)], labels=["L", "C", "R"], order=10)
    write("IRT-cross", "IRT cross", "four cardioids at the corners of a 20 cm square, pointing diagonally outwards",
          [(-0.1, 0.1, 45.0, CARDIOID), (0.1, 0.1, -45.0, CARDIOID), (-0.1, -0.1, 135.0, CARDIOID), (0.1, -0.1, -135.0, CARDIOID)], labels="FL FR BL BR".split(), order=20)
    write("Ring-4-cardioids", "Ring of 4 cardioids", "four cardioids on a circle of 1 m radius, pointing outwards, at 45, -45, 135 and -135 degrees",
          ring([45.0, -45.0, 135.0, -135.0], 1.0, CARDIOID), labels="FL FR BL BR".split(), order=10)
    write("Ring-5-cardioids", "Ring of 5 cardioids", "five cardioids on a circle of 1.5 m radius at the ITU angles 0, +-30 and +-110 degrees, pointing outwards",
          ring([30.0, 0.0, -30.0, 110.0, -110.0], 1.5, CARDIOID), labels="L C R Ls Rs".split(), order=20)
    write("Ring-8-cardioids", "Ring of 8 cardioids", "eight cardioids on a circle of 1.5 m radius, 45 degrees apart, pointing outwards, the first at the front",
          ring([0.0, -45.0, -90.0, -135.0, 180.0, 135.0, 90.0, 45.0], 1.5, CARDIOID), order=20)
    write("Ring-8-supercardioids", "Ring of 8 supercardioids", "as Ring-8-cardioids, with sharper supercardioids",
          ring([0.0, -45.0, -90.0, -135.0, 180.0, 135.0, 90.0, 45.0], 1.5, SUPER), order=21)
    # Dolby Atmos beds: the ITU azimuths (counter-clockwise from the front), the top speakers 45 degrees up. The LFE (4) is excluded.
    bed_5 = [(30.0, 0.0, False), (-30.0, 0.0, False), (0.0, 0.0, False), (0.0, 0.0, True), (110.0, 0.0, False), (-110.0, 0.0, False)]
    bed_7 = [(30.0, 0.0, False), (-30.0, 0.0, False), (0.0, 0.0, False), (0.0, 0.0, True), (90.0, 0.0, False), (-90.0, 0.0, False), (135.0, 0.0, False), (-135.0, 0.0, False)]
    tops = [(45.0, 45.0, False), (-45.0, 45.0, False), (135.0, 45.0, False), (-135.0, 45.0, False)]
    write("Atmos-7.1.4-cardioids", "Atmos 7.1.4", "12 cardioids on a sphere of 1 m radius around the head, in the order L, R, C, LFE, Lss, Rss, Lrs, Rrs, Ltf, Rtf, Ltr, Rtr; the top four are tilted 45 degrees up; the LFE (4) is excluded",
          dome(bed_7 + tops, 1.0, CARDIOID), labels="L R C LFE Lss Rss Lrs Rrs Ltf Rtf Ltr Rtr".split(), order=10)
    write("Atmos-5.1.4-cardioids", "Atmos 5.1.4", "10 cardioids on a sphere of 1 m radius around the head, in the order L, R, C, LFE, Ls, Rs, Ltf, Rtf, Ltr, Rtr; the top four are tilted 45 degrees up; the LFE (4) is excluded",
          dome(bed_5 + tops, 1.0, CARDIOID), labels="L R C LFE Ls Rs Ltf Rtf Ltr Rtr".split(), order=10)
    # The larger beds, channel order as in Dolby's "additional channels for immersive audio": the wide pair at 60 degrees, the top middle pair at 90.
    wide = [(60.0, 0.0, False), (-60.0, 0.0, False)]
    tops_6 = tops[:2] + [(90.0, 45.0, False), (-90.0, 45.0, False)] + tops[2:]
    for name, title, layers, labels in (
            ("Atmos-7.1.6-cardioids", "Atmos 7.1.6", bed_7 + tops_6, "L R C LFE Lss Rss Lrs Rrs Ltf Rtf Ltm Rtm Ltr Rtr"),
            ("Atmos-9.1.4-cardioids", "Atmos 9.1.4", bed_7 + wide + tops, "L R C LFE Lss Rss Lrs Rrs Lw Rw Ltf Rtf Ltr Rtr"),
            ("Atmos-9.1.6-cardioids", "Atmos 9.1.6", bed_7 + wide + tops_6, "L R C LFE Lss Rss Lrs Rrs Lw Rw Ltf Rtf Ltm Rtm Ltr Rtr")):
        write(name, title, f"{len(layers)} cardioids on a sphere of 1 m radius around the head, in the order {', '.join(labels.split())}; the top ones are tilted 45 degrees up; the LFE (4) is excluded",
              dome(layers, 1.0, CARDIOID), labels=labels.split(), order=10)
    # The 2L cube (Morten Lindberg, 2L): omnidirectional microphones in a cube, one for each loudspeaker of a 7.0.4 (Auro-3D / Atmos) layout, each one feeding its own loudspeaker.
    # Seven in the base layer (front L, C, R in a row, the side pair, the rear pair), four above the corners in the height layer. The cube is 1 m on a side (Lindberg uses 0.4 to 1.2 m,
    # by the size of the ensemble); the base layer is at ear height, the height layer a metre above. The exact positions of the centre and the sides are an approximation.
    edge = 1.0
    half = edge / 2.0
    base_z, top_z = EAR_HEIGHT, EAR_HEIGHT + edge
    cube = []
    for x, y, azimuth in [(-half, half, 45.0), (half, half, -45.0), (0.0, half, 0.0), (-half, 0.0, 90.0), (half, 0.0, -90.0), (-half, -half, 135.0), (half, -half, -135.0)]:
        cube.append((x, y, azimuth, OMNI, base_z, 0.0, False))
    for x, y, azimuth in [(-half, half, 45.0), (half, half, -45.0), (-half, -half, 135.0), (half, -half, -135.0)]:
        cube.append((x, y, azimuth, OMNI, top_z, 0.0, False))
    write("2L-cube-7.0.4-omni", "2L cube 7.0.4", "11 omnidirectional microphones in a 1 m cube after Morten Lindberg's 2L recordings, in the order L, R, C, Lss, Rss, Lrs, Rrs, Ltf, Rtf, Ltr, Rtr; the base layer at ear height, the height layer 1 m above the front and rear corners (an approximation: the positions are not published exactly)",
          cube, labels="L R C Lss Rss Lrs Rrs Ltf Rtf Ltr Rtr".split(), order=10)
    # Sources of the figures for the named techniques are given in each file's description.
    write("Stereo-Blumlein", "Stereo Blumlein", "two coincident figure-8s at +-45 degrees",
          [(0.0, 0.0, 45.0, EIGHT), (0.0, 0.0, -45.0, EIGHT)], labels=["L", "R"], order=14)
    lfe = (0.0, 0.0, 0.0, OMNI, EAR_HEIGHT, 0.0, True)
    def flat(x, y, yaw, pattern):
        return (x, y, yaw, pattern, EAR_HEIGHT, 0.0, False)
    write("5.1-cardioids", "5.1 cardioids", "cardioids on a circle of 1.5 m radius at the ITU angles, in the order L, R, C, LFE, Ls, Rs; the LFE (4) is excluded",
          [flat(*m) for m in ring([30.0, -30.0, 0.0], 1.5, CARDIOID)] + [lfe] + [flat(*m) for m in ring([110.0, -110.0], 1.5, CARDIOID)],
          labels="L R C LFE Ls Rs".split(), order=11)
    write("7.1-cardioids", "7.1 cardioids", "cardioids on a circle of 1.5 m radius, in the order L, R, C, LFE, Lss, Rss, Lrs, Rrs; the LFE (4) is excluded",
          [flat(*m) for m in ring([30.0, -30.0, 0.0], 1.5, CARDIOID)] + [lfe] + [flat(*m) for m in ring([90.0, -90.0, 150.0, -150.0], 1.5, CARDIOID)],
          labels="L R C LFE Lss Rss Lrs Rrs".split(), order=30)
    write("OCT-surround", "OCT surround", "supercardioids 70 cm apart facing sideways, a cardioid 8 cm ahead, two rear cardioids 1 m apart and 40 cm back; L, R, C, LFE, Ls, Rs; the LFE (4) is excluded. Figures as in the 3D-MARCo recordings, zenodo.org/records/4018010",
          [flat(-0.35, 0.0, 90.0, SUPER), flat(0.35, 0.0, -90.0, SUPER), flat(0.0, 0.08, 0.0, CARDIOID), lfe,
           flat(-0.5, -0.4, 180.0, CARDIOID), flat(0.5, -0.4, 180.0, CARDIOID)], labels="L R C LFE Ls Rs".split(), order=20)
    write("Fukada-tree", "Fukada tree", "five cardioids: L and R 2 m apart, C 1 m ahead, the rear pair 2 m apart and 2 m back; L, R, C, LFE, Ls, Rs; the LFE (4) is excluded. Figures from soundonsound.com/glossary/fukada-tree",
          [flat(-1.0, 0.0, 60.0, CARDIOID), flat(1.0, 0.0, -60.0, CARDIOID), flat(0.0, 1.0, 0.0, CARDIOID), lfe,
           flat(-1.0, -2.0, 120.0, CARDIOID), flat(1.0, -2.0, -120.0, CARDIOID)], labels="L R C LFE Ls Rs".split(), order=21)
    write("Hamasaki-square", "Hamasaki square", "four figure-8s in a square of 2 m, facing sideways so that their nulls point forward and back. Figures from dpamicrophones.com/dictionary/h/hamasaki-square",
          [(-1.0, 1.0, 90.0, EIGHT), (1.0, 1.0, -90.0, EIGHT), (-1.0, -1.0, 90.0, EIGHT), (1.0, -1.0, -90.0, EIGHT)],
          labels="FL FR BL BR".split(), order=30)
    write("Ring-6-cardioids", "Ring of 6 cardioids", "six cardioids on a circle of 1.5 m radius, matching the symmetric hexagon",
          ring([30.0, -30.0, -90.0, -150.0, 150.0, 90.0], 1.5, CARDIOID), order=20)
    print(f"Wrote {len(list(OUT.glob('*.xml')))} setups to {OUT}")


if __name__ == "__main__":
    main()
