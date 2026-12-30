# Selection card, tables and per-channel sound model (approved 2026-12-30)

From the notes in docs/feedback.md, agreed with drawings.

## Sound model (ViMiC)
- The source and microphone exponents become decimal values (0..9), one per source and per microphone, replacing the
  global settings. "Restrict polarity" becomes one value per microphone. Saved sessions keep their sound: the old
  global values are copied to every channel.

## Selection card (all plug-ins)
- M and S are small buttons in the title line, after the name; grey when off, red (mute) and amber (solo) when on.
- Values that belong together share one grey area: position (X Y and Height or Spread), pattern (Yaw Pitch Pattern
  Exponent), level (Trim). Fields keep their ordinary width; Trim alone is a third of the card.
- ViMiC microphones: Trim with Polarity (Restricted / Bipolar) below it in a narrow column, and a large top view of
  the pattern beside them. Dragging the picture turns the microphone or source.

## Tables
- An Edit/View switch in the top row. In View the values are dimmed and locked; loading a setup still works.
- ViMiC: a small drawing of the pattern beside its number; columns Exponent and Polarity.
- Narrower columns, a visible window border, the same up/down arrows as the Selection card.

## Small fixes
- Level meters do not show a stale peak when switched on; the range is -60..0 dB for sources and speakers.
- A larger plug-in title in ViMiC (all plug-ins alike). A Focus button between the zoom buttons: the fitted view in
  one click; the zoom buttons then reach the full range.
