# VecPan3D: design

3D vector base amplitude panning, the 3D sibling of VecPan. Written 31 December 2026 and built the same night without a review
round, at Trond's request; every point under **Assumptions** is open to change.

## Decided by Trond (before this spec)
- Name VecPan3D; feels like VecPan except for 3D.
- A virtual speaker at the centre of square faces; spread is a cone, the centre radius a sphere; height 0 = the listener's ears.
- 2D position files open with height 0; VecPan sessions are unaffected.
- Sources below a layout with nothing below fold onto the horizontal ring; layouts with lower-hemisphere speakers must work.
- One pad view at a time: Top / Side / Back / 3D; the 3D view is display only.
- Dome and T-design presets up to 64 speakers; his own 60-channel setup; direct import of IEM/SPARTA GenericLayout JSON.

## Approaches
1. **Extend the shared UI with height** (chosen): per-channel `z` parameters through the existing per-source / per-speaker columns
   (as ViMiC's height), a choice of plane in `FieldComponent`, spherical coordinates where a plug-in uses height. Every table,
   group, file, OSC and Hints feature is kept.
2. A separate 3D pad and tables inside VecPan3D: no risk to the other plug-ins, but everything is written twice and drifts.
3. Parameters `x, y, z` in the shared layout for every plug-in: changes the parameter list of the existing plug-ins.

## Panning law (`VecPan3D/core`, namespace `vecpan3d`, JUCE-free)
- Only speaker **directions** matter. The triangulation is the convex hull of the unit direction vectors.
- A planar hull face with four or more corners gets a virtual speaker at its centre; its power is shared equally by the corners.
- Where the speakers do not surround the listener, **fold points** are added (nadir if no speaker is below -10 degrees, zenith if none
  is above +10, and the horizontal axes if the listener is still not enclosed). Their gain is thrown away and the rest renormalised,
  so that a source below a dome is panned exactly as VBAP would pan it on the ring straight above. Straight under or over such a
  point the direction says nothing: there the sound is blended into an even share over the speakers next to the fold point.
- Spread (metres) is a cone of half-angle atan(spread / distance); the squared gains of 19 directions in it are averaged.
- Centre radius: a sphere in which the sound blends towards an even share over all speakers (as VecPan).
- Outside rolloff: beyond the reference sphere (distance of the farthest speaker). Constant power inside.

## Plug-in
Plugin code `Vc3D`, state tag `VecPan3D`, bundle id `no.trondlossius.vecpan3d`, files `VecPan3DSources` / `VecPan3DSpeakers`.
Host parameters: as VecPan (`centreRadius`) plus `src<N>z` and `spk<N>z` (-100..100 m, default 0).

## Assumptions to check
1. Polar mode is spherical: azimuth, elevation, distance (direct distance, not horizontal). It is the default.
2. Side view is seen from the right (front to the right); Back view from behind (right to the right).
3. A JSON layout whose radii are all 1 holds directions only and is placed at 5 m (half the default room).
4. Imaginary speakers in a JSON file are skipped (the plug-in adds its own virtual points); `Gain` becomes the trim.
5. Presets come from SAF (ISC) and our own constructions. Blue Ripple, APL Virtuoso and Rapture3D layouts are left out: no
   licence that allows redistribution. The domes in the menu are our own.
6. Which layout a new instance gets for each channel count (see the processor).
7. No control of virtual speakers in the window: they are automatic.

## Added while building (also to check)

- The 3D view is for looking only, and has no hover or selection by click. The "perceived direction" marker of VecPan is not drawn.
- The domes (16, 20, 24, 32, 64) are this project's own ring designs; 24 channels start with "Dome 24", not 22.2.
- The flat "5.1.4 bed" and "7.1.4 bed" of the family are left out of VecPan3D's menu (the real layouts replace them).
- LFE channels are placed at half the radius at ear height, excluded, as in the flat layouts.
