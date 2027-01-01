# Test signal

## Why
In hosts that only know a number of channels (Reaper) it is hard to verify that output 3 reaches loudspeaker 3, and
it helps to hear a position before there is audio on the track.

## Approaches
1. **A T button in the Selection card** (chosen), also in the pad's right-click menu, plus "Test all" in the table windows.
2. A test mode in which every click plays noise: quick, but easy to leave on, and it competes with select and drag.
3. Right-click only: adds nothing to the window, but is hard to discover.

## Design
- **Speaker (microphone) test:** noise to that one output channel. Ignores mute, solo and exclude; follows Trim.
- **Source test:** noise replaces that source's input and is panned like any audio (mute, solo, trim apply).
- **Signal:** pink noise, -24 dBFS RMS, bursts of 0.7 s with 0.3 s between, 10 ms ramps. One channel gets three bursts, then the test stops (changed 2027-01-01; it repeated until stopped before).
- The track's other audio is faded out while testing (10 ms, no clicks).
- **Test all** (a table window): one burst per channel in use, in number order, then stops. The button reads Stop meanwhile.
- The sounding source or speaker is ringed on the pad and tinted in its table.
- Never saved, not a host parameter, stops when the plug-in window closes or the channel goes out of use.
- T needs exactly one source or speaker selected; it works in View (testing changes nothing).
- The table windows have a T column (added after trying it), beside Mute and Solo, which also works in View.

## Left to the implementation
Colour of the lit button and the ring.
