# Three-dimensional speaker layouts (VecPan3D)

Written by `scripts/make_vecpan3d_layouts.py`; regenerate rather than edit. Positions are on a sphere of 5 m, height 0 at the
listener's ears.

| Layouts | Origin |
|---------|--------|
| Atmos 5.1.2 ... 9.1.6, 22.2, Cube, Lebedev 26, Dome 16 / 20 / 24 / 32 / 64 | computed in the script (the domes are this project's own ring designs, not those of any product) |
| T-design 4 ... 60, Covering 9 ... 64 | `saf_utility_loudspeaker_presets.c` of the Spatial Audio Framework, ISC licence (below) |
| 60 channels symmetric | the author's own layout (`60 channels symmetric.json`, a SPARTA export) |

Not included, because no licence that allows redistribution was found: Blue Ripple's domes, APL Virtuoso's layouts, Rapture3D's.

## Licence of the T-designs and spherical coverings

Copyright 2016-2018 Leo McCormack

Permission to use, copy, modify, and/or distribute this software for any purpose with or without fee is hereby granted,
provided that the above copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR
CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT,
NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
