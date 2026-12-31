# ChannelCheck (steps 1 and 2)

## Why
With immersive plug-ins in Reaper it is often unclear which channel a plug-in takes for which speaker, and in what
order it returns them. ChannelCheck is a light utility to find out. It is put before and after the plug-in in doubt.

## Goals
- Send a test signal to one channel at a time, or to all in turn, and see what arrives, on any number of channels up to 64.
- Two instances find the channel map by themselves and show it.
- Next to no CPU, no latency, and no effect on the audio when nothing is switched on or the plug-in is bypassed.

**Not now:** rerouting and channel order names (step 3, the matrix), presets per third-party plug-in, spatial anything.

## Approaches
1. **Two instances that talk, inside one process** (chosen): Send announces the channel it is testing, Return listens.
2. Meters and test signal only: simple, but the user has to watch and note the map by hand. This is step 1, and it stays usable alone.
3. One instance that hosts the plug-in in doubt: no pairing, but it becomes a plug-in host. Far too large.

## The window

Revised 31 December 2026, to take less of the screen: a strip per channel instead of a row.

```
ChannelCheck                      [16]  Test all
[Alone | Send | Return]  [ Send menu ]
Host layout: ...
       1  2  3  4  5  6  7  8    9 10 ...
  -3   |  |  |  |  |  |  |  |    meters
 -12   |  |  |  |  |  |  |  |
 From  1  3  2  4+ 5  6  7  8    (Return only)
       M  M  M  ...
       S  S  S  ...
       T  T  T  ...
```

- Strips in groups of 8, up to 32 in a row, then a second row. The window has a fixed size that follows the count.
- M, S and, a little apart, T.
- Meter colour is a gradient fixed to the scale (green, yellow at -12, orange at -6, red from -3), marks at -12 and -3.
- From: the loudest source, `+` if there are more, amber if not the channel's own number. Resting on the meter lists
  every source with its level, with or without Hints.
- A Return also lists the sent channels that came back nowhere. The map stays until the next pass.

## Behaviour
- **Channels:** 1..64, limited to the track's. Channels above the count pass through untouched.
- **Test signal:** the one of the spatial plug-ins (pink noise, -24 dBFS RMS, 0.7 s bursts, fades). The noise replaces the
  channel and the others of this instance are faded out. M and S do not affect it.
- **Mute and Solo:** host parameters, saved. The header says so whenever anything is muted or soloed.
- **Roles:** Alone (default), Send, Return. Alone and Send differ only in that Send can be listened to.
- **Pairing:** no link numbers. With one Send, every Return joins it. With several, a menu names them by track; two on one
  track are numbered. A Return keeps its choice with the session. A duplicated track gets its own identity.
- **Test all from either end:** a Return's button asks its Send to run the pass, so one window is enough.
- **Window closed:** Reaper destroys a window when another effect in the chain is selected, so a test does **not** stop
  with the window. Test all ends by itself; a single T stops after 30 s. It is never saved. (My call, unlike the spatial
  plug-ins, where closing the window stops it.)
- **Which channel came from which:** while a pass or a T is running, a Return counts for that sent channel whatever it
  hears from the burst's start until the next burst. Outputs within 30 dB of the loudest, and above -60 dBFS, are listed
  with their level relative to it. With other sound on the track the map would be wrong, so the Return says when it
  hears sound before the test starts.
- **Delay:** the pass leaves 1 s between bursts, so returns up to about 1 s late are attributed correctly (Penteo reports
  about 0.2 s). The delay itself is not shown: tracks processed ahead of time would make the figure wrong.

## Limits
- Both instances must run in one process and be the same format (VST3 with VST3). Reaper's "run as separate process"
  breaks the pairing; meters and tests still work.
- Two tests running through the same signal path cannot be told apart.
- A plug-in that needs particular input (an ambisonic decoder) cannot be mapped with single-channel noise.

## Parts
- `ChannelCheck/core` (`channelcheck`, no JUCE): the list of Sends in the process (fixed slots, lock-free for the audio
  thread) and the detector that turns announced channels and output levels into a map.
- `ChannelCheck/Source`: processor (an ordinary `juce::AudioProcessor`, not `SpatialProcessor`) and editor, with the
  shared look, buttons, hints and `tlos::TestSignal` (which gets a settable gap).
- `ChannelCheck/tests`: core tests with simulated reordering, delay and spread; a processor test with a Send and a Return
  and a channel swap between them.
- VST3, AU, Standalone (AAX optional). Plugin code `ChCk`, manufacturer `Tlos`, state tag `ChannelCheck`.

## To confirm by hand in Reaper
Pairing across a chain and across tracks, track names in the menu, and the map through Penteo while the transport is
stopped and playing.

## Name
ChannelCheck. A web search on 2026-12-30 found no audio plug-in of that name. This is not a trademark search.

## Left to the implementation
Window size and row height, how 64 rows scroll, meter fall time.
