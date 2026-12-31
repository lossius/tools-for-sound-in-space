# ChannelOrder

## Why
Immersive plug-ins and Reaper disagree about which channel belongs to which speaker. Makers use different orders for
the same format, and one host name ("Nuendo", "ITU") means different things to different makers. ChannelOrder puts a
track's channels into the order a plug-in wants, and puts them back afterwards. ChannelCheck stays the tool that shows
whether it came out right.

## Goals
- Reorder channels by speaker label between named orders, or by a custom order.
- Two instances on either side of a plug-in that stay in step: set one, the other does the opposite.
- Safe to leave in a mix: a change of order is the only thing it can do. No latency, next to no CPU.
- A project plays the same after reopening, whether or not the two instances find each other.

**Not now:** gain, polarity, downmixing, copying or summing channels, ambisonic orders (ACN/FuMa), presets named after
products, Auro-3D and 22.2 named orders (the makers disagree and none is verified; use Custom), applying a map measured
by ChannelCheck.

## Approaches
1. A "Reorder" view in ChannelCheck: one plug-in, but a permanent routing fix would sit beside test signals and solo.
2. **A separate small plug-in (chosen):** only reorders, safe to leave in a chain, looks like ChannelCheck.
3. ChannelCheck applies the inverse of a measured map: no presets to get wrong, but only for plug-ins that pass sound
   straight through. A possible later addition.

Reaper's pin connector can already swap channels by hand, and general routing matrices exist. What ChannelOrder adds is
named orders and the linked pair.

## The window

Revised 31 December 2026: smaller, and listed by input.

```
ChannelOrder   12 channels            [ 7.1.4 ▾ ]  Swap
From  [ L R C LFE · sides · tops · rears ▾ ]
To    [ L R C LFE · sides · rears · tops ▾ ]
Link  [ Alone | Before | After ]        [ Before ▾ ]
 In        Out      In        Out
  1 L    →   1       9 Lrs  →  11
  2 R    →   2      10 ...
```

- One row per input: number, speaker, output. Blocks of 8, up to three side by side, then underneath. A channel that
  moves is bright with an amber output; the others are faint. Inputs beyond the format show a dash.
- **Custom:** each row has a menu of outputs.
- **Swap** exchanges From and To.
- The Hints switch and explanations as in ChannelCheck, the author's name lower left. The window has a fixed size that
  follows the track's channel count.

## Orders
Channels are matched **by label only**, never by angle. An order is named by its blocks, so the name is the content.
Menus carry no product names. "sides · rears · tops" means Lss Rss, then Lrs Rrs, then Ltf Rtf Ltr Rtr; six tops are
front, middle, rear (Ltf Rtf Ltm Rtm Ltr Rtr) unless the name says otherwise.

| Format | Orders offered | Where seen (for this document only) |
|---|---|---|
| 5.1 | `L R C LFE Ls Rs` | SMPTE, ITU |
| | `L C R Ls Rs LFE` | film |
| | `L R Ls Rs C LFE` | DTS |
| 7.1 | `L R C LFE · sides · rears` | Virtuoso, the ab decoder, dearVR |
| | `L R C LFE · rears · sides` | O7A VST |
| | `L C R · sides · rears · LFE` | O7A AAX |
| 5.1.4 | `L R C LFE Ls Rs · tops` | Virtuoso, the decoder |
| | `L R C LFE · tops · Ls Rs` | Virtuoso "Logic" |
| 7.1.2 | `L R C LFE · sides · rears · tops` | Virtuoso, the decoder, dearVR |
| 7.1.4 | `L R C LFE · sides · rears · tops` | Virtuoso "Atmos", Penteo "ITU", Fiedler preset |
| | `L R C LFE · sides · tops · rears` | the decoder, Penteo "ITU Alt", Fiedler's guess |
| | `L R C LFE · rears · sides · tops` | Virtuoso and dearVR in Nuendo, O7A VST |
| | `L C R · sides · rears · LFE · tops` | O7A AAX |
| 7.1.6 | `L R C LFE · sides · front tops · rear tops · rears · middle tops` | the decoder |
| 9.1.6 | `L R C LFE · wides · sides · rears · tops` | Virtuoso |
| | `L R C LFE · sides · rears · wides · tops` | Fiedler Composer and preset |
| | `L R C LFE · sides · front tops · rear tops · rears · wides · middle tops` | Spacelab, the decoder |
| | `L R C LFE · rears · sides · wides · front tops · rear tops · middle tops` | dearVR in Nuendo |
| | `L R C LFE · rears · sides · front tops · rear tops · middle tops · wides` | Blackhole Immersive on a 16-channel track in Reaper |

9.1.4 has no order here because none has been read from a source; use Custom until one is.

Before building, each row is checked again against its source; a row that cannot be confirmed is left out.

**From** is the order the signal arrives in, **To** the order it leaves in. Choosing another format sets both to its
first order.

**Custom** (a choice in the Format menu, without From and To): any number of channels, 1 to 64. Each input row has a menu of outputs. Choosing an output that another
input has swaps the two, so the order is always a permutation and nothing is lost or doubled.

## Behaviour
- **Channel n in the window is track channel n**, whatever layout the host names. JUCE reorders channels for named
  layouts; the plug-in must undo that. In Reaper (VST3) the first N speakers keep their order (tested at 12).
- **Too few channels** for the format: everything passes through unchanged, and the window says so.
- **Defaults:** a new instance changes nothing (From and To the same) until something is chosen. Nothing is chosen for
  you from the channel count, since the count does not say what the track holds.
- **Changing the order** while audio runs cross-fades over 20 ms.
- **Parameters:** format, From, To and the custom order are host parameters, so undo and automation work. The link
  role and partner are session state.

## The link
- Roles: **Alone** (default), **Before**, **After**.
- An **After** follows a Before and applies the opposite order. Its order controls are read-only and say whom it
  follows. With one Before it joins it by itself; with several, a menu names them by track (numbered if equal).
- The After keeps a saved copy of what it last followed, and plays it if the Before is missing.
- A Before never changes because of an After.
- **Bypass:** while the Before is bypassed, the After passes through. This depends on what the host tells a bypassed
  plug-in. It is to be tried in Reaper first; if Reaper does not tell reliably, it is left out and the window says that
  both must be bypassed together.
- **Warning** when the two see different channel counts.
- As for ChannelCheck: same format (VST3 with VST3) and one process.

## Parts
- `ChannelOrder/core` (`channelorder`, no JUCE): labels, the table of orders, the permutation from From to To and its
  inverse, the custom order, and the list of Befores in the process (lock-free for the audio thread).
- `ChannelOrder/Source`: an ordinary `juce::AudioProcessor` and its editor, with the shared look and hints.
- `ChannelOrder/tests`: every table order is a permutation of its format's labels; From to To and back is the identity;
  processor tests for reordering, too few channels, the pair, a missing partner, saving and loading, named layouts.
- VST3, AU, Standalone (AAX optional). Plugin code `ChOr`, manufacturer `Tlos`, state tag `ChannelOrder`.
- README and CLAUDE.md sections.

## To confirm by hand in Reaper
1. ChannelCheck Send, ChannelOrder Before, ChannelOrder After, ChannelCheck Return: every channel comes back on itself.
2. With the After removed, the Return's map matches the two orders chosen.
3. Pairing, bypass, and channel numbers at 6, 8, 12 and 16 channels.
4. All of the above once more with the AU build. AU names speaker layouts in its own way, so nothing learnt with VST3
   is taken to hold for AU until seen.

## Left to the builder
How the list of Befores shares code with ChannelCheck's list of Sends, the layout details of the window, and the
wording of hints.

## Name
ChannelOrder. Two web searches on 2026-12-31 found no audio plug-in of that name. This is not a trademark search.
