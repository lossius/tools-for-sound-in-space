# Test signal: implementation plan

**Spec:** ../specs/2026-12-30-test-signal-design.md

1. `shared/core` `tlos::TestSignal` (`TestSignal.h/.cpp`), test-first in `CoreTests.cpp`: level, bursts, fades, the sequence.
2. `SpatialProcessor`: `setTestSignal / testAll / stopTestSignal / getTestSignal / isTestingAll`; audio thread
   `beginTestSignal` (source input) and `endTestSignal` (speaker output), called by all four `processBlock`s; processor test.
3. UI: T in `SelectionPanel`, entry in the pad menu, ring on the pad, "Test all" and row tint in the tables; editor test.
4. CLAUDE.md, GUI.md, README; build, ctest, doxygen, Release, pluginval, commit.
