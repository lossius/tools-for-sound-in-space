# ChannelOrder Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A utility plug-in that reorders a track's channels between named speaker orders, alone or as a linked pair round another plug-in.

**Architecture:** `ChannelOrder/core` (no JUCE) holds the speaker labels, the order tables, the permutation maths and the list of Befores. The processor works out the permutation on the audio thread from parameter atomics and static tables (no allocation), and applies it through a preallocated scratch buffer. The editor is one row per channel.

**Tech Stack:** C++20, JUCE 9.0.7, CMake, the shared `TlosCore` / `TlosUI`.

**Spec:** `docs/superpowers/specs/2026-12-31-channelorder-design.md`

## Global Constraints
- 1..64 channels, in = out. No latency. No gain, polarity, downmix, copy or sum; the output is always a permutation.
- Channel n in the window is track channel n.
- Labels only, never angles. Menus carry no product names.
- VST3, AU, Standalone (AAX optional). Code `ChOr`, manufacturer `Tlos`, state tag `ChannelOrder`, bundle `no.trondlossius.channelorder`.
- Real-time rules of CLAUDE.md in `processBlock`. SPDX header and Doxygen comments on everything; no new doxygen warnings.
- `core` never includes JUCE. Do not put anything ChannelOrder-specific in `shared/`.
- Commit steps run only if the user has said to commit; work on branch `feature/channelorder`.

## Review Focus
- An order chosen on a track with too few channels: everything passes through, nothing goes silent (Task 3).
- A block larger than announced in `prepareToPlay`: processed in pieces, no overrun (Task 3).
- A saved session with an order index beyond its format's list, or a broken custom map (two outputs, one input): clamped or identity, never a lost channel (Task 3).
- Two instances set to After, or an After on a track before its Before is loaded: no feedback, saved copy plays (Task 4).
- A duplicated track carrying the Before's identity: the copy takes a new one (Task 4).

---

### Task 1: Core: labels, orders, permutations

**Files:** Create `ChannelOrder/CMakeLists.txt` (only the two subdirectories for now), `ChannelOrder/core/CMakeLists.txt` (as `ChannelCheck/core`, target `ChannelOrderCore`), `core/include/channelorder/Orders.h`, `core/src/Orders.cpp`, `ChannelOrder/tests/CMakeLists.txt`, `tests/CoreTests.cpp`. Modify root `CMakeLists.txt` (`add_subdirectory(ChannelOrder)`).

**Interfaces (produces, namespace `channelorder`):**
- `enum class Speaker : std::uint8_t { L, R, C, LFE, Ls, Rs, Lss, Rss, Lrs, Rrs, Lw, Rw, Ltf, Rtf, Ltm, Rtm, Ltr, Rtr };`
- `const char* labelOf (Speaker) noexcept;`
- `struct Order { const char* name; std::span<const Speaker> speakers; };`
- `struct Format { const char* name; std::span<const Order> orders; };`
- `std::span<const Format> formats() noexcept;` (5.1, 7.1, 5.1.4, 7.1.2, 7.1.4, 7.1.6, 9.1.6)
- `using Mapping = std::array<std::uint8_t, 64>;` (`m[output]` = input, zero-based)
- `Mapping identity() noexcept; Mapping between (const Order& from, const Order& to) noexcept; Mapping inverse (const Mapping&) noexcept; void assign (Mapping&, int output, int input) noexcept; bool isPermutation (const Mapping&) noexcept;`

- [ ] **Step 1:** Re-read each row of the spec's order table in its source (manuals in the GoodReader folder, notes in memory `channelcheck-design`). Drop a row that cannot be confirmed, and say so in the spec.
- [ ] **Step 2: Failing tests**
```cpp
for (const auto& f : formats())
    for (const auto& o : f.orders)
    {
        CHECK (sortedSpeakers (o) == sortedSpeakers (f.orders[0]));       // same labels, none twice
        CHECK (isPermutation (between (f.orders[0], o)));
        CHECK (inverse (between (f.orders[0], o)) == between (o, f.orders[0]));
    }
// 7.1.4: from sides-tops-rears to sides-rears-tops
const auto m = between (order ("7.1.4", 1), order ("7.1.4", 0));
CHECK (m[6] == 10 && m[7] == 11 && m[8] == 6 && m[11] == 9 && m[12] == 12);
auto c = identity(); assign (c, 0, 4);
CHECK (c[0] == 4 && c[4] == 0 && isPermutation (c));
```
(`order (format, index)` and `sortedSpeakers` are test helpers.)
- [ ] **Step 3:** Build `ChannelOrderCoreTests`; expect compile errors. Implement the tables as `constexpr` arrays in the order of the spec's rows; names are built from the blocks, e.g. `"L R C LFE · sides · rears · tops"`.
- [ ] **Step 4:** `ctest --test-dir build-xcode -C Debug -R ChannelOrderCore` passes. Commit "ChannelOrder: orders and permutations".

### Task 2: Core: the list of Befores

**Files:** Create `core/include/channelorder/Link.h`, `core/src/Link.cpp`; extend `CoreTests.cpp`. Follow `ChannelCheck/core/.../LinkRegistry.h` for claim, release, setName, senders (mutex) and find, onlyBefore (lock-free).

**Interfaces (produces):**
- `struct Announced { Mapping mapping; int channels; int needed; bool bypassed; };`
- `class Befores { static constexpr int kSlots = 32; static Befores& shared(); int claim (std::uint64_t id); void release (int); void setName (int, const std::string&); std::vector<Before> list() const; int find (std::uint64_t) const noexcept; std::uint64_t only() const noexcept; void publish (int, const Announced&) noexcept; bool read (int, Announced&) const noexcept; };`

`publish`/`read` use a per-slot sequence counter with the mapping in atomics; `read` returns false for slot -1, a free slot or a torn value (the caller keeps what it had).

- [ ] **Step 1: Failing tests:** claim twice with one id gives -1 the second time; `only()` is 0 with none and with two; a published value reads back equal; `read (-1, a)` is false; a writer and a reader thread for 100000 rounds never read a mapping that is not a permutation.
- [ ] **Step 2:** Implement, run, commit "ChannelOrder: the list of Befores".

### Task 3: Processor: reordering on its own

**Files:** Create `ChannelOrder/Source/PluginProcessor.{h,cpp}`, `PluginEditor.{h,cpp}` (empty window for now), `tests/ProcessorTests.cpp`; complete `ChannelOrder/CMakeLists.txt` in the shape of `ChannelCheck/CMakeLists.txt`.

**Interfaces (produces):** `class ChannelOrderAudioProcessor : public juce::AudioProcessor`; parameter IDs `format` (choice: the formats, then "Custom"), `from`, `to` (int 0..7), `map1`..`map64` (int 1..64, default n); `Mapping getMapping() const noexcept;` (what the next block applies, identity if passing through); `bool isTooNarrow() const noexcept;`; `void setFormat (int);` (also sets from and to to 0); `void assignCustom (int output, int input);` (one gesture for both changed parameters).

- [ ] **Step 1: Failing tests** (each channel filled with its number; `run` processes blocks past the fade)
```cpp
configure (p, 12); CHECK (run (p)[c] == c for all c);                         // a new instance changes nothing
p.setFormat (k714); set (p, "from", 1); set (p, "to", 0);
CHECK (out[6] == 10 && out[8] == 6);
configure (p, 8);  CHECK (p.isTooNarrow() && out[c] == c for all c);
configure (p, 16); CHECK (out[12] == 12 && out[15] == 15);                    // beyond the format
prepare (p, 16, 64); CHECK (a block of 512 gives the same samples as 8 blocks of 64);
set (p, "to", 7);  CHECK (mapping is a permutation);                           // index beyond the list: last order
// custom: two maps naming one input -> identity; save/load restores format, from, to and the map
// during a change no sample exceeds the larger of the two sources and no step exceeds 1/960 of their difference
```
- [ ] **Step 2:** Implement: `isBusesLayoutSupported` as ChannelCheck's; `processBlock` computes the mapping from the atomics and the static tables, copies the input to the scratch buffer in pieces of at most the prepared size, writes each output, and cross-fades linearly over 20 ms when the mapping changes.
- [ ] **Step 3:** Run `ChannelOrderProcessorTests`, commit "ChannelOrder: the processor".

### Task 4: The pair

**Files:** Modify `PluginProcessor.{h,cpp}`, `tests/ProcessorTests.cpp`.

**Interfaces:** Consumes `Befores`. Produces `enum class Role { Alone, Before, After };` `Role getRole() const; void setRole (Role); std::vector<Choice> getBefores() const; void setChosenBefore (std::uint64_t); std::uint64_t getFollowed() const noexcept; bool isFollowedBypassed() const noexcept; bool channelCountsDiffer() const noexcept;`

The After applies `inverse (announced.mapping)`. A 10 Hz timer copies it into the state property `followed` (64 numbers), which plays when no Before is found. Identity, duplicate handling and track names as in ChannelCheck.

- [ ] **Step 1: Failing tests:** Before (7.1.4, 1 → 0) and After in series on 12 channels give the input back; the After follows a change of the Before; two Afters and no Before pass through; the Before destroyed, the After still undoes it; a loaded After state with no Before loaded undoes it; `processBlockBypassed` on the Before makes the After pass through; 12 against 16 channels sets `channelCountsDiffer()`; restoring one Before's state into a second gives the second a new identity.
- [ ] **Step 2:** Implement, run, commit "ChannelOrder: the linked pair".

### Task 5: Track channels under named layouts

**Files:** Create `ChannelOrder/Source/TrackChannels.{h,cpp}`; use it in `processBlock`; extend `ProcessorTests.cpp`.

**Interfaces (produces):** `std::array<int, 64> trackChannels (const juce::AudioChannelSet&, juce::AudioProcessor::WrapperType) noexcept;` (element i = the track channel of the plug-in's channel i; computed in `prepareToPlay`).

VST3: the track order is what `getSpeakerOrder` in `juce_VST3Common.h` lists for the set's arrangement (copy the rows for the sets JUCE can report; do not derive them from `getSpeakerType`, which gives the rear surrounds the wrong bits). A set with no row keeps its order. AU: rank them by their place in the set's layout tag in `juce_CoreAudioLayouts_mac.h`. Discrete sets and other wrappers: identity.

- [ ] **Step 1: Failing tests**
```cpp
CHECK (first (8,  create7point1(),     VST3) == { 0,1,2,3,6,7,4,5 });
CHECK (first (12, create7point1point4(), VST3) == { 0,1,2,3,6,7,8,9,10,11,4,5 });
CHECK (first (12, create7point1point4(), AU)   == { 0,1,2,3,4,5,8,9,10,11,6,7 });
CHECK (identity for create7point1SDDS() and discreteChannels (16) under VST3);
```
The 7.1 and 7.1.4 values were checked against `getSpeakerOrder`; check the AU one against its header.
- [ ] **Step 2:** Implement; the processor permutes by track channel, so a processor test under a 7.1.4 layout moves the same track channels as under a discrete one. Commit "ChannelOrder: track channel numbers".

### Task 6: The window

**Files:** Modify `PluginEditor.{h,cpp}`; create `tests/EditorTests.cpp` (shape of ChannelCheck's, PNG with a path argument). Layout as in the spec; `tlos::ScopedLook`, `SegmentedSwitch`, `CountMenu` is not needed (the count is the track's), `HelpBar`; every control has a tooltip and help title.

**Interfaces (produces, for tests):** `getFormatMenu()`, `getFromMenu()`, `getToMenu()`, `getSwapButton()`, `getRoleSwitch()`, `getBeforeMenu()`, `getRowText (int)`, `getInputMenu (int)`, `getNotice()`.

- [ ] **Step 1: Failing tests:** choosing 7.1.4 and From 1 changes row 7's text; Swap exchanges the two menus; "Custom" shows an input menu per row and hides From and To; choosing an input swaps two rows; as After, format, From, To and Swap are disabled; on 8 channels with 7.1.4 the notice says the track has too few channels; as After on 16 with a Before on 12 it says the counts differ; the height follows 2, 12 and 32 channels (rows capped at 16).
- [ ] **Step 2:** Implement, run, look at the PNG, commit "ChannelOrder: the window".

### Task 7: Docs, CI and validation
- [ ] README and CLAUDE.md sections; `.github/workflows/build.yml` and `scripts/validate.sh` list ChannelOrder wherever they list ChannelCheck; plugin code noted in CLAUDE.md.
- [ ] Full `ctest` passes; `doxygen Doxyfile` shows only the old README warning; `PLUGIN=ChannelOrder BUILD_DIR=build-xcode scripts/validate.sh` says SUCCESS. Release build last, so that it is the installed one. Commit "ChannelOrder: documentation and CI".

### Task 8: By hand in Reaper (the user, or with their leave)
- [ ] The four checks of the spec's "To confirm by hand in Reaper", VST3 and then AU.
- [ ] If Reaper does not tell a bypassed Before reliably, remove the bypass following and say in the window that both must be bypassed.
