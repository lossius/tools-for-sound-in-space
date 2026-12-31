# ChannelMeter

Approved 31 December 2026 from a mockup.

**Intent:** only the level meters of ChannelCheck, in a window small enough to leave open beside other plug-ins.

- Audio passes untouched; no host parameters, nothing saved; 1 to 64 channels, in = out.
- A vertical meter per track channel with its number, groups of 8, up to 32 in a row, then another row. The window has a
  fixed size that follows the channel count.
- Sample peak, -60..0 dBFS, the gradient and the -12 / -3 marks of ChannelCheck, numbers at -3, -12, -24, -48.
- Peak hold: a thin line per channel until a click on the meters. It stays while the window is closed.
- The author's name lower left. No Hints switch; a tooltip on the meters says what a click does.

**Approaches:** (1) ChannelCheck with its buttons hidden: no new plug-in, but keeps its parameters, linking and size.
(2) A plug-in of its own sharing the meter drawing: chosen.
