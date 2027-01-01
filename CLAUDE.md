# TriPan (part of "Tools for Sound in Space")

This repository is the start of a family of spatial audio plugins that share code (`shared/`). TriPan is the first;
DBAP ("DistPan"), 2D VBAP ("VecPan") exist; ViMiC is planned and should look and behave like TriPan (same pad, tables, groups, import/export).

Free, AGPLv3-licensed audio plugin (VST3, AU, Standalone; AAX optional) for macOS and Windows.
Distributes n source channels to m speaker channels (up to 64 each). Sources and speakers lie in
one 2D plane, positions are xy plugin parameters. For each source, the speakers are triangulated
(Delaunay), the triangle containing the source is found, and the source is panned only to that
triangle's three speakers using barycentric weights, power-normalised so overall intensity is constant.

## Layout
- `shared/core/` — `TlosCore` (namespace `tlos`): what every plugin shares, in pure C++20: `Vec2`/`VirtualSpeaker`, `SourceGains`
  (the result of any panning method), channel limits, `SourceGroups` and the group geometry, and the lock-free `Exchange<T>`.
  **Must never include JUCE.**
- `shared/ui/` — `TlosUI` (namespace `tlos`, JUCE): `Parameters.h` (host parameters), `SpatialProcessor` (processor base class),
  `FieldComponent` (the pad), `SpatialEditor` (the window), `PositionTableWindow`, `PositionIO`.
- `shared/tests/` — tests of `TlosCore` (`TlosCoreTests`, `TlosExchangeTests`).
- `TriPan/core/` — `TriPanCore` (namespace `tripan`): triangulation, gains, virtual speakers, speaker layout. **Must never include JUCE.**
- `TriPan/Source/` — the plugin: `PluginProcessor` (derives from `SpatialProcessor`; panning), `TriPanField` (derives from
  `FieldComponent`; draws the triangulation and links), `PluginEditor` (a thin `SpatialEditor`).
- `TriPan/tests/` — tests of `TriPanCore`, the processor and the editor, run through `ctest`.
- `DistPan/` — the second plugin (DBAP, see below): `core/` (`DistPanCore`, namespace `distpan`, JUCE-free), `Source/`, `tests/`.
- `VecPan/` — the third plugin (2D VBAP, see below): `core/` (`VecPanCore`, namespace `vecpan`, JUCE-free), `Source/`, `tests/`.
- `VecPan3D/` — 3D VBAP, VecPan with height (see below): `core/` (`VecPan3DCore`, namespace `vecpan3d`, JUCE-free), `Source/`, `tests/`.
- `ChannelCheck/` — a utility plugin that tests channel routing (see below): `core/`, `Source/`, `tests/`.
- `ChannelOrder/` — a utility plugin that reorders channels (see below): `core/`, `Source/`, `tests/`.
- `ChannelMeter/` — a utility plugin that shows every channel's level (see below): `Source/`, `tests/`.
- `ViMiC/` — the fourth plugin (virtual microphone control, see below and `ViMiC/DESIGN.md`): `core/` (`ViMiCCore`, namespace `vimic`, JUCE-free), `Source/`, `tests/`.
- `cmake/TlosPlugin.cmake` — what every plugin's CMake needs: `TLOS_PLUGIN_FORMATS`, `tlos_finish_plugin(<target>)` (libraries, JUCE groups, install after build).
- `JUCE/` — git submodule, pinned to a release tag. Do not edit.

### Adding a plugin
Copy the shape of `DistPan/` (the simplest one): its own `core/` (only the panning method), `Source/` and `tests/`; call `juce_add_plugin(... FORMATS ${TLOS_PLUGIN_FORMATS})`, then `tlos_finish_plugin(<target>)`; add the folder
in the root `CMakeLists.txt`. Add its processor and editor tests with `tlos_add_plugin_test(<name> <target> <source>)`, which links no JUCE module of its own.
Link JUCE modules and `TlosUI` PRIVATE (never PUBLIC): whatever links a module compiles it again. Choose a new plugin code (TriPan `TrPn`, DistPan `DsPn`, VecPan `VcPn`, VecPan3D `Vc3D`, ViMiC `ViMc`); the manufacturer code stays `Tlos`.
Parameters of the panning method are passed to the `SpatialProcessor` constructor (they follow the shared ones); controls for them
are added in the editor with `addPanningDial()` (or `addSettingsRow()` for what is set once). The processor derives from `tlos::SpatialProcessor` and implements `processBlock`, `refreshLayout()`
(called by a 30 Hz timer and after layout changes: build what the audio thread needs and hand it over with `tlos::Exchange<T>`),
`getName()`, `createEditor()`; it passes its own saved-state tag to the base (keep it stable). Virtual speakers are optional
(`supportsVirtualSpeakers()`, `findAutomaticVirtualSpeakers()`). The editor passes a `FieldComponent` subclass and the text of the name
of its overlay in the Show menu to `SpatialEditor`; the pad's three hooks are `updateOverlay` (follow the layout), `paintOverlay` (draw under the sources,
switched in the Show menu) and `getLinkGains` (which speakers a source feeds, drawn as links and share arcs for what is in focus; `showsLinksAtRest()` says whether the links of the sources out of focus are drawn faintly). Position files are named after the plugin
(`<Name>Sources` / `<Name>Speakers`) and any plugin of the family imports the other's files. Parameter IDs (`src1x`, ...) and the
state tags are part of saved sessions: do not change them. Do not put anything plugin-specific in `shared/`.

## Every plug-in window
- **The author's name "Trond Lossius", linking to https://trondlossius.no, is in the lower left corner of every plug-in's window.** Use `tlos::AuthorLink` (`shared/ui` `Controls.h`); `SpatialEditor` has it already. A plug-in with its own editor adds it below the Hints row, and its editor test checks it with `tlos::test::findAuthorLink` (`shared/tests/HelpChecks.h`).

## Build and test
```
git submodule update --init
cmake -B build -G Xcode          # or: cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug (artefacts are in build/TriPan/TriPan_artefacts/)
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```
On macOS every build but Debug is installed (`cmake/InstallPlugin.cmake`; a Debug build glitches in a host;
`-DTLOS_INSTALL_DEBUG=ON` installs it anyway, for debugging there): every build of an AU target (`TriPan_AU`, `DistPan_AU`, `VecPan_AU`, `ViMiC_AU`) likewise copies the bundle to `~/Library/Audio/Plug-Ins/Components`
(`-DTLOS_INSTALL_AU=OFF`, `-DTLOS_AU_INSTALL_DIR=...`). Every build of a VST3 target also copies the bundle to `~/Library/Audio/Plug-Ins/VST3`
(`-DTLOS_INSTALL_VST3=OFF` disables it; `-DTLOS_VST3_INSTALL_DIR=...` changes the folder; CI and
the signing script turn it off).

Validation: `scripts/validate.sh` (`PLUGIN=DistPan` for the other plugin, `BUILD_DIR=...` for an Xcode build folder) builds the Release VST3 and runs pluginval at strictness 10
(passes as of M5). pluginval can only scan an AU that is installed in ~/Library/Audio/Plug-Ins/Components.
For threading checks, build `TriPanProcessorTests` in a separate dir with
`-DCMAKE_CXX_FLAGS=-fsanitize=thread` (clean as of M5); it includes a test that automates parameters
on one thread while another processes audio.

CI (`.github/workflows/build.yml`, macOS and Windows): builds with Ninja and a ccache that is kept between runs, then runs all tests and
pluginval at strictness 10 on every VST3. Pull requests build the runner's own architecture (arm64 on macOS) without link-time
optimisation (`-DTLOS_LTO=OFF`); `main` and version tags build universal with it. The Windows files of a tag are built without the cache.
JUCE is by far most of what is compiled: link JUCE modules PRIVATE, or every format and test compiles them again.

AAX (optional): `-DTLOS_ENABLE_AAX=ON` (JUCE bundles the AAX SDK since 9.0.6 and it is used automatically); every AAX target then copies the bundle to Avid's system plug-in folder (`-DTLOS_INSTALL_AAX=OFF`, `-DTLOS_AAX_INSTALL_DIR=...`). The bundled SDK (2.10) is
offered under Avid's licence or GPLv3 (its LICENSE.txt); Pro Tools still only loads AAX plugins signed through Avid's PACE.

IDE layout (Xcode / Visual Studio): `source_group` calls in the CMake files give the project navigator the groups
`Sources`, `Core` (each with `src` and `include`), `Tests`, and `JUCE` (one subgroup per JUCE module, each with `src` =
the compiled `.mm/.cpp` units and `include` = the module's headers, added to the `TriPan` target only so the IDE lists
them). Headers must be listed in `target_sources` to show up; add new plugin files there and to the `source_group` lists.

Documentation: every file has a Doxygen `@file`/`@brief` block and every class, function, member and constant has a
`/** */` comment (also private ones and the test helpers; unnamed parameters in declarations should be named so that
`@param` works). `doxygen Doxyfile` (brew install doxygen) writes HTML to `build/doxygen/html` and must report no
warnings; keep it that way when adding code.

## DistPan (DBAP)
- Gain law (`DistPan/core/src/Dbap.cpp`): `g_i = w_i / sqrt(sum w_j^2)`, `w_i = (d_i^2)^(-a/2)`, `d_i^2 = dx^2 + dy^2 + blur^2 + spread^2` (floored at 1e-12),
  `a = rolloffDb / 6.0206`. Every speaker takes part; non-finite speakers get 0; at most 64 speakers; result is a `tlos::SourceGains` with entry i = speaker i.
- Extra host parameters (global ones in the Global group right after the shared global ones, the weights in each speaker's group): `rolloff` (1..12 dB, default 6), `blur` (0..5 m, default 0.2), then `spk<N>weight` (0..1, default 1, N = 1..64).
  Weights enter the law as `w_i / d_i^a` before the normalisation (`distpan::computeGains(..., weights)`; empty span = all 1; negative = 0; non-finite = 1); the processor reads them every block (not through the
  published snapshot) and recomputes every source's cached gains when they change. The speaker table shows them through the generic `SpatialProcessor::getSpeakerColumn()` hook (title, file attribute, parameter IDs, limits),
  which also carries them in speaker files (`weight` attribute, same "any entry defines it for all" rule as trim). IDs and the state tag `DistPan` are part of saved sessions.
- Processor: `refreshLayout()` publishes the speaker positions (`SpeakerSet` with an id) through `tlos::Exchange`; `processBlock` computes dense per-source gain rows
  (cache key: position, spread, rolloff, blur, set id), ramps linearly per block, fades speakers that leave "Number of Speakers". No virtual speakers (`supportsVirtualSpeakers()` is false).
- Editor: `DistPanField` always marks the convex hull of the included speakers (`paintBackdrop` -> `FieldComponent::paintFalloffRegion`, see below; no toggle) and links only for gains within 20 dB of the strongest; two dials (DBAP rolloff, DBAP blur) are in the Panning card.

## VecPan (2D VBAP)
- Gain law (`VecPan/core/src/Vbap.cpp`, namespace `vecpan`): `vecpan::Layout` (built off the audio thread when the speakers change; directions sorted by azimuth, for every neighbouring pair the inverse of the 2x2 matrix of the two
  unit direction vectors, `wide` for gaps >= 180 deg) and `computeGains(layout, source, spread, VbapSettings{outsideRolloffDb})`. Azimuth is counter-clockwise from the front (`x = -d sin(az)`, `y = d cos(az)`, the OSC convention).
  Source direction p between a pair: g = p L^-1 (clamped >= 0), scaled to sum of squares 1; in a wide gap (speakers that do not surround the listener) the two bounding speakers cross-fade with cos/sin of the angle
  fraction (continuous, constant power; the layout with a gap of exactly 180 deg is the one place where it is not). One speaker gets everything; a source at the origin is shared equally. Same-direction speakers (1e-9 rad) count as one (lowest index);
  a speaker at the origin or with a non-finite position takes no part. Reference radius (`Layout::referenceRadius()`) = distance of the farthest finite speaker; speakers are taken to be at that distance. Spread (metres) = angular width atan(spread / distance): the squared gains of three directions (az, az +- width) are averaged. The distance inside the layout has no effect; outside it
  the shared `outsideFactor` of `max(0, distance - referenceRadius)` applies (a circle, not the hull as in TriPan/DistPan; the hull only decides whether there is any falloff: it needs an area, so a stereo pair keeps its level).
  Centre radius (`VbapSettings::centreRadius`, host parameter `centreRadius`, 0..5 m, default 0.5, 0 = off): the directional power is weighted by smoothstep(d / r) for d < r and the rest is an even share over all speakers (all of it at
  the origin), so a source passing through the listener is continuous (constant power throughout); from r outwards it is plain VBAP.
- One host parameter of its own, the global `centreRadius` (`VecPanParameters.h`; OSC `/vbap/centre`), no virtual speakers, no speaker column. `defaultCoordinateMode()` is Polar. The processor is DistPan's without weights: `SpeakerSet{Layout, channelOf, id}` through `tlos::Exchange`,
  gain cache keyed by position, spread, outside rolloff, centre radius and set id. State tag `VecPan`, plugin code `VcPn`, bundle ID `no.trondlossius.vecpan`; position files `VecPanSources` / `VecPanSpeakers`.
- Editor: `VecPanField` always draws the reference circle (dashed, `FieldComponent::paintBackdrop`, only if the hull has an area) and a thin line (TriPan's triangulation colour) between every two neighbouring speakers that are not a wide gap ("Speaker pairs" in the Show menu) and links to the speakers a source feeds; for sources in focus (with Links on) `paintSourceFocus` shows where they are heard: a dashed line to a hollow ring on the reference circle (also drawn if the circle isn't, for a layout without an area), placed from the gains (`vecpan::perceivedAzimuth`, so behind a stereo pair it is in front), fading with `vecpan::directionalWeight` inside the centre radius, with an arc for a spread; in the Panning card a Centre radius dial and a "Place speakers on circle" button = `VecPanAudioProcessor::placeSpeakersOnCircle()`: included speakers to the reference radius, direction kept, via `SpatialProcessor::setSpeakerPositions`, one undo step, independent of Edit/View). Speakers at different distances are deliberately left to a separate gain/delay compensation plugin (not written).
- Open design questions (nothing decided): distance attenuation or distance-dependent spread inside the layout (deliberately not done; only the centre blend uses distance), a gain/delay compensation plugin for speakers at different distances (separate from VecPan), and a 3D (triplet) VBAP.

## VecPan3D (3D VBAP; spec `docs/superpowers/specs/2026-12-31-vecpan3d-design.md`, with the assumptions to check)
- Gain law (`VecPan3D/core/src/Vbap3d.cpp`): the triangles are the faces of the convex hull of the speakers' unit directions, with a virtual speaker in the middle of every flat face of 4+ corners (power shared by the corners)
  and fold points (gain discarded) where the speakers do not surround the listener. Spread = a cone (19 directions), centre radius = a sphere, outside rolloff beyond the sphere of the farthest speaker.
- Heights: `SpatialProcessor::usesHeight()` (only VecPan3D). The plug-in's per-channel columns with attribute `z`, parameters `src<N>z` / `spk<N>z` (-100..100 m, 0 = the listener's ears). The shared UI then offers planes on the pad
  (`FieldComponent::Plane`), spherical polar coordinates, `z` / `az el dist` in position files (flat files give z = 0), IEM/SPARTA JSON layouts, ADM-OSC height and submenus in the setup menu (root attribute `menu`).
  VecPan, TriPan, DistPan and ViMiC do not use any of it.
- Pad (`VecPan3DField`): switch Top / Side / Back / 3D (state `padView`); the 3D view is drawn by the subclass and is for looking only. Code `Vc3D`, state tag `VecPan3D`, bundle id `no.trondlossius.vecpan3d`.
- Layouts: `layouts/vecpan3d/*.xml`, written by `scripts/make_vecpan3d_layouts.py`; origins and licences in `layouts/vecpan3d/README.md`. Do not add layouts without a licence that allows redistribution.

## ViMiC (virtual microphone control; milestones 1-4: direct sound, source directivity, early reflections, cross-fade and performance)
The model, the parameter list and the milestones are in `ViMiC/DESIGN.md` (the C++ of the Jamoma `j.vimic~` and the manual were read as references; nothing is copied, see its section 2).
- Core (`ViMiC/core`, namespace `vimic`, JUCE-free): `Directivity` (`directivity (a, w, cos, restrictPolarity)` = `(a + (1 - a) cos)^w`, preset ratios), `Path` (`PathSettings`, `Microphone{position, yaw, pattern}`, `distanceGain`, `speedOfSound`
  = `331.3 + 0.606 T`, `computeDirectPath (source, mic, settings)` -> gain, distance (3D with the global source / mic heights), delay; the gain is clamped to `[0 or -1, 1]`), `DelayLine` (one per source: circular buffer, `write` a block, then
  `addTap (out, n, delay0, delay1, gain0, gain1)` per microphone: 4-point Hermite (Catmull-Rom) interpolation, delay and gain change linearly across the block (so a moving source gives a Doppler shift), smallest delay 2 samples = the reported latency;
  a constant delay takes a contiguous, vectorisable path).
- Processor (`ViMiC/Source`): the DistPan structure. Outputs are microphones (`getOutputNoun()` "Microphone"); `usesSpread()` and `usesOutsideRolloff()` are false (spread column, circle, Option-drag and the outside rolloff slider are hidden; the host parameters stay).
  Per source and microphone a gain and a delay are cached (key: source position; everything else, the microphone set, yaw, pattern, the 13 global parameters and the sample rate, is compared each block and recomputes all). Delay mode **Relative** (default): `tau - min tau`
  over the microphones that take part (so no latency to speak of); **Absolute**: the true time of flight (Doppler). Every delay gets `+ kMinDelay` samples; a change of mode restarts the ramps. A path that was silent starts at its new delay, one that becomes silent keeps its last.
  Host parameters (global, after the shared ones): `distanceLaw` (Inverse/Exponential), `distancePower` q 0..9 (1), `distanceDb` 0..60 dB/m (6), `minDistance` 0.1..10 m (1), `delayMode`, `temperature` (20),
  `directGain`, `outputGain` (dB); per microphone `spk<N>exponent` (w, 0..9, 1) and `spk<N>polarity` (restrict polarity, on), per source `src<N>exponent` (earlier versions had the global `micPower`, `micPolarity`, `sourcePower`; `adoptLegacyPatternSettings()` copies them to every channel), per microphone `spk<N>yaw` (-180..180 degrees, counter-clockwise from the front; the default layout points every microphone outwards via `layoutWasReset`) and `spk<N>pattern` (a, 0..1, 0.5).
  OSC: `/speaker/N/exponent|polarity`, `/source/N/exponent`, `/vimic/law|power|db|mindist|delaymode|temperature|sourceheight|micheight|directgain|gain` and `/speaker/N/yaw|pattern`. Host parameter names say "Microphone N ..." (`PluginParameters::outputNoun`); IDs stay `spk<N>...`.
- Source directivity (milestone 2): per source host parameters `src<N>yaw` (-180..180 degrees, counter-clockwise from the front, default 0; the default layout makes every source face the centre via `layoutWasReset`) and `src<N>pattern` (a, 0..1, default 1 = omni), and the global
  `src<N>exponent` (0..9, 1); `vimic::Source{position, yaw, pattern, ..., exponent}`, `sourceDirectivity (a, w, cos phi)` = `max (0, (a + (1 - a) cos phi)^w)` (a source never radiates in anti-phase); phi is the angle between the source's axis and the direction from the source to the microphone, so the
  path gain is distance law x microphone pattern x source pattern. Static orientation only: the manual's "center" and "follow" modes and a free-form (1 degree table) directivity are not done. The shared per-source columns (`getSourceColumns()`, `PluginParameters::perSource`, source files, OSC `/source/N/yaw|pattern`) carry them; OSC `/vimic/sourcepower`.
  The source cache key includes position, yaw and pattern. The pad draws, for every source with a pattern below 1, its radiation lobe (40 px for a gain of 1) and an arrow along its yaw in the source's colour.
- Pad: `ViMiCField::paintOverlay` (Show menu "Microphone patterns", on by default) draws the pickup lobe of every microphone in use (a polar plot of `|directivity|`, 34 px for a gain of 1, rotated by the yaw, faint, in `colours::pattern`, brighter when pitched up and darker when down (`patternColour`, also in the Selection card picture), so it isn't mistaken for the draggable square) with a line along its axis (none for omni); links = direct-path gains within 20 dB of the strongest.
- Height and pitch (3D): every source and microphone has its own host parameters `src<N>height` / `spk<N>height` (0..40 m above the floor, default 1.5; there are no global heights any more) and `src<N>pitch` / `spk<N>pitch` (-90..90 degrees, positive up, default 0), next to yaw and pattern; each has four per-channel columns
  (Height (m) `z`, Yaw, Pitch, Pattern; files, tables and OSC `/source|speaker/N/z|yaw|pitch|pattern`). `vimic::axisOf (yaw, pitch)` = `(-sin yaw cos pitch, cos yaw cos pitch, sin pitch)` is the pointing direction of microphones and sources in 3D (direct path and reflections: the angles are taken
  between this axis and the 3D direction). The pad is a plan view: a lobe and an arrow are drawn shortened by `cos pitch` (never below 0.2). `layouts/microphones/2L-cube-7.0.4-omni.xml` (11 omnis in a 1 m cube, base layer at ear height, height layer 1 m above the four corners; an approximation of Lindberg's 2L cube), `Atmos-7.1.4-cardioids.xml` and `Atmos-5.1.4-cardioids.xml` (12 and 10 cardioids on a 1 m sphere around the head, tops 45 degrees up at 2.2 m, LFE excluded).
- Microphone setups: `layouts/microphones/*.xml` from `scripts/make_microphone_setups.py` (stereo AB / XY / ORTF / NOS, Decca tree, IRT cross, rings of 4, 5 and 8); the processor test imports each.
- Early reflections (milestone 3, `ViMiC/core`: `Room`, `Absorption`, `Filter`, `Reflections`): shoebox room centred on the origin (`x` in +-width/2, `y` in +-depth/2, floor z = 0, ceiling z = height; walls Left, Right, Front, Rear, Floor, Ceiling).
  `vimic::images (order)` is the table of images (Allen-Berkley per-axis index pairs (p, n): `u' = (1 - 2p) u + 2nL`, hits on the low wall `|n-p|`, on the high wall `|n|`): 1, 7 or 25 entries, the direct sound first, then 6 first-order and 18 second-order images (6 between two parallel walls
  and 12 over two axes); j.vimic~ renders only the 12 cross-axis second-order images (its "18 reflections" are 6 + 12), this plugin renders all 18. Images with the same hits share a filter class (1, 7 or 22 classes). `computeImagePath` = distance law over the unfolded path x microphone pattern for the
  arrival direction x source pattern for the direction towards the microphone image of the reverse wall order (`micImagePosition`) x order gain x `insideFactor` (a source or microphone outside the walls fades its reflections within 0.5 m) , threshold to 0.
  Absorption per wall in three bands (percent of energy, presets in `surfacePresets()`); the pressure factor is `sqrt (1 - percent / 100)` (as in j.vimic~'s `percentToGain`), multiplied per wall hit (`bandGains`). The colour of a path is `gl low + gm mid + gh high` of the band signals of `BandSplitter`
  (air 2nd-order Butterworth low-pass first, then low = LP at the lower crossover, mid = difference of the two low-passes, high = rest, so the bands add up to the input exactly), done once per source: the wall sequence changes only three gains per class, written with `DelayLine::writeMix` (gains ramp across the block).
  The filtered copies are in the **reflection bank** (`ReflectionBank`: per source a splitter, per source and class a delay line), made on the message thread in `refreshLayout()`/`refreshBank()` (sized for the room: three times the diagonal, a quarter more, never shrunk; new when sources, classes, block size or
  sample rate change) and handed over with `tlos::Exchange`; the audio thread is its only user (mutable members). Without a bank (or with too few classes) reflections are silent. Paths are indexed `(source, output channel, image)`, `kMaxImages` = 25; delays of reflections are relative to the shortest direct path in Relative mode.
  Host parameters: `roomWidth/Depth/Height` (1..40 m, 10/10/3), `reflOrder` (Off/1st/2nd, default Off), `refl1Gain`, `refl2Gain` (dB), `renderThreshold` (-100 = off ... -20 dB), `airCutoff` (500..19000 Hz, 10000), `absorbLowMid` / `absorbMidHigh` (crossovers, 500 / 3500) and `absorb<Wall><Band>` (18, defaults drywall walls, wood floor, plaster ceiling);
  only the last 21 (from `FilterFirst`) change filters instead of paths. OSC `/vimic/roomwidth|...|absorb<wall><band>` (all 41 model parameters, two-part addresses; the shared limit is 64). Pad: the room outline (`paintFalloffRegion` style), always. The pad starts at 6 m (`defaultRoomHalfExtent()`, so the 10 x 10 m room fits). The room size (dials Width, Depth, Height) and the reflection order (a menu) are in the main window's Panning card, titled "Room" (`addPanningDial`, `addPanningControl`), no longer in the settings tabs. Settings window: sections Direct sound / Room and early reflections / Wall absorption, with `AbsorptionPanel`
  (a menu of surface presets per wall and "Apply to all", three sliders per wall; menus follow the parameters). The settings window now scrolls (`SettingsWindow` has a `juce::Viewport` and is as tall as fits on the screen); `addRow` takes a height and an empty caption (whole-width control), `addSection` adds a heading.
  Memory: roughly sources x 21 classes x (capacity + block) floats (a 10 x 10 x 3 m room at 48 kHz: about 6 MB for 8 sources).
- Delay modes (milestones 1 and 4): one host parameter `delayMode`, a choice of four (`vimic::params::DelayMode`: RelativeSmooth (default), RelativeCrossFade, AbsoluteDoppler, AbsoluteCrossFade; `isAbsolute()`, `isCrossFade()`), plus the global `fadeThreshold` (0.02..10 ms, 0.5) and `fadeTime` (5..500 ms, 50) (enum `Global::DelayModeIndex`, `FadeThreshold`, `FadeTime`);
  the editor greys out the two fade sliders in the smooth modes. The delay is relative (`tau - min tau`) or absolute in all four; the render is smooth (interpolated delay ramps, Doppler when absolute) or a cross-fade. In the cross-fade modes a path is rendered with a **held delay** (`heldDelay`) that
  only changes by a fade: when the target delay is further from the held one than the threshold and the path is not fading, `fadeFrom` = held, held = target, `fadeAt` = 0; a fading path has two taps (old delay with weight 1 - p, new with p, p = samples / fadeLength, linear across each chunk, so
  the weights of the gain ramp are exact), and `fadeAt` advances by the chunk (-1 when done); a path that was silent, a restart and a switch of the mode take the path to its target delay at once. Changes during a fade wait for its end (as in j.vimic~). Both taps have a constant delay (the contiguous vectorised path). A source that moves all the time gives a series of fades; on
  average the pitch still follows the Doppler shift, so it is for small or discontinuous moves (the design note's "no Doppler" was too simple).
- Performance work (milestone 4): `DelayLine::addTap` with a changing delay reads in runs of constant integer drift (contiguous input, smooth weights: vectorisable; checked against the exact interpolation of every sample); the per-block copies and loops cover only the sources in use and the images that exist or are fading out (`imageLimit`, `lastImageCount`).
  Cost (Release, 512-sample blocks at 48 kHz): direct sound 64 x 64: 0.5 ms static / 2.7 ms moving; 8 x 8 with 2nd-order reflections 0.32 / 0.94 ms; 16 x 16: 1.1 / 3.4 ms (was 6.5 ms and 10 ms for the moving cases).
- Not yet (design note, later milestones): the manual's source orientation modes, ViMiC-namespace OSC aliases, optional intensity normalisation, a better arrangement of the very tall settings window.

## ChannelCheck (routing test utility; spec `docs/superpowers/specs/2026-12-30-channelcheck-design.md`)
- Not a spatial plugin: its processor is an ordinary `juce::AudioProcessor` (not `SpatialProcessor`), its editor its own; from `shared/` it uses `TestSignal` (with `setGap`, 1 s here, and `burstCount`), the look, `LetterButton`, `CountMenu`, `SegmentedSwitch` and `HelpBar`. Plugin code `ChCk`, state tag `ChannelCheck`, parameters `numChannels`, `mute<N>`, `solo<N>`; role (Alone/Send/Return), sender followed, identity and hints are session state.
- Core (`ChannelCheck/core`, `channelcheck`, JUCE-free): `LinkRegistry` (the Sends of this process in 32 fixed slots; `publish/read` of `Announcement{channel, burst, pass, all}` and pass requests are lock-free) and `Detector` (a Return's map: for each sent channel, the outputs within 30 dB of the loudest and above -60 dBFS, gathered from a burst's start until the next, or 1.2 s after the test stops).
- Window: a `ChannelStrip` per channel (number, meter, source in a Return, M, S, gap, T), groups of 8, 32 to a row, fixed size that follows count and role. The meter gradient is fixed to the scale (`ChannelStrip::colourAt`), ticks at -12 and -3 dB. The list of a channel's sources is a `HelpOverlay` card shown on hover whether Hints is on or not (it is a reading).
- Identity is a random 63-bit number saved with the state; a duplicate (duplicated track) gets a new one when it claims a slot. Senders are named by track (`updateTrackProperties`), numbered if equal. A test does not stop when the window closes (Reaper destroys it when another effect is selected); one channel stops after 30 s, bypass ends it.
- Under the title the editor shows the speaker layout the host gave the plug-in (`getHostLayoutText/Explanation`). **JUCE remaps channels for a named VST3 arrangement** (`ChannelMapping` in `juce_VST3Common.h`): `processBlock` gets them in `AudioChannelSet` order (7.1.4: L R C Lfe, sides, tops, rears), not in the track's (VST3: rears before sides), so a plug-in channel index need not be the track channel. ChannelOrder, ChannelMeter and the four panners undo it (`tlos::trackChannels`, below); ChannelCheck itself does not. Seen in Reaper (VST3): an N-channel track gets the first N speakers of VST3's list (4: unnamed, 6: 5.1, 8: 7.1 SDDS, 10 and up: unnamed), for which the order stays the track's (tested at 12).
- Step 3 (rerouting) became its own plug-in, ChannelOrder.

## ChannelOrder (channel reordering utility; spec `docs/superpowers/specs/2026-12-31-channelorder-design.md`)
- An ordinary `juce::AudioProcessor`; plugin code `ChOr`, state tag `ChannelOrder`; parameters `format` (the named formats, then Custom), `from`, `to` (index of an order), `map<N>` (custom input of output N); role (Alone/Before/After), followed Before, identity, the copy of what was followed and hints are session state. In = out channels, 1..64. The output is always a permutation.
- Core (`ChannelOrder/core`, `channelorder`, JUCE-free): `Orders` (speaker labels, the tables of named orders, `between/inverse/assign`; a `Mapping` element is the input an output takes) and `Link` (`Befores`: 32 slots, a seqlock per slot). Orders are matched by label; add a row only with a source (the spec's table).
- The After applies the inverse of what the Before announces; a bypassed Before (`processBlockBypassed`) makes it pass through; a chosen or once joined Before that is missing is not replaced by another; a duplicated pair follows its own copy (`Befores::afters`, `findCopyOf`). An order that names channels the track lacks passes through (`isTooNarrow`).
- Mappings speak of **track** channels. `tlos::trackChannels` (`shared/ui` `TrackChannels.h`) undoes JUCE's reordering under named layouts (VST3: the table and speaker list of JUCE 9.0.7, compared with JUCE's own mapping by the processor tests; AU: read from JUCE's CoreAudio layout table). No AAX build (its `CMakeLists.txt` removes the format).
- A change is cross-faded over 20 ms; a change during a fade waits for its end.
- Window: a row per **input** (the mapping itself is per output; the editor shows its inverse), blocks of 8, up to 3 across, fixed size that follows the channel count. Moved channels have an amber output number.

## ChannelMeter (level meter; spec `docs/superpowers/specs/2026-12-31-channelmeter-design.md`)
- An ordinary `juce::AudioProcessor`, plugin code `ChMt`; no parameters and no saved state. In = out, 1..64; the audio is never written. Peaks and held peaks are atomics in the processor (so a held peak survives the window), indexed by **track** channel (`tlos::trackChannels`). No AAX.
- The meter itself is shared with ChannelCheck: `tlos::paintMeter/meterColour/meterLevel` (`shared/ui` `Meter.h`). It has no Hints switch (no controls), so its editor has a `juce::TooltipWindow` for the one tooltip.

## Channel N is channel N of the track
In TriPan, DistPan, VecPan and ViMiC, source N and speaker N are **track** channel N, also where JUCE reorders a named layout (VST3 7.1, 7.1.4, ...; AU 7.1.4): `SpatialProcessor::processorLayoutsChanged()` turns `tlos::trackChannels`
into a list of channel swaps for each bus, and `processBlock` calls `inputsToTrackOrder()` before anything reads the input and `outputsToHostOrder()` last, so panning, gains, meters and the test signal all count track channels. A new panner
must do the same (`shared/tests/TrackOrderChecks.h` checks it). AAX is not handled (`trackChannels` returns the order unchanged). Sessions saved before this change play on other channels under these layouts; there is deliberately no migration.

## Real-time rules (processBlock)
- No allocation, locks, file/network I/O, or logging.
- Triangulation is computed off the audio thread (on parameter change) and handed over lock-free
  (atomic pointer swap / double buffer).
- Apply gain changes with per-block ramps to avoid zipper noise.

## Design decisions
- Fixed parameter set: 64 sources and 64 speakers, each with x and y (256 parameters), allocated up front.
  Entries beyond the active channel count are inactive.
- Bus layouts: any enabled layout up to 64 channels (discrete, standard, or ambisonic orders 1-7 as
  channel-count carriers). n inputs and m outputs may differ.
- Gain law (TriPan/core/src/Gains.cpp): barycentric weights w, g_i = w_i / sqrt(sum w_j^2), so sum g^2 = 1.
  Triangulation is Bowyer-Watson with a relative in-circle tolerance (cocircular layouts such as
  squares and rings are handled). Coincident speakers: first wins, later ones get no signal.
  Non-finite speaker positions are ignored.
- GUI look and layout: **`docs/design/GUI.md`** (read it before changing anything visual). Colours, type and drawing are in `shared/ui` `LookAndFeel.*` (`tlos::colours`, `tlos::LookAndFeel`, `ScopedLook` on every window: editor, tables, settings);
  plugins set no colours of their own. Controls without a JUCE widget are in `Controls.*` (`SegmentedSwitch` with a ComboBox-like interface, `Dial` around a slider, `MenuButton`, `LampButton`, `CountMenu`). Bright colour means source.
- The editor (base size 1100x800, `kBaseWidth/Height`): header over the 700 px square pad: plugin name top left; **Show** menu (the plugin's overlay, Links, Levels; `createShowMenu/chooseShowItem`), x,y / Polar switch, Group | Ungroup, zoom
  (`tlos::IconButton` magnifiers), ending at the pad's right edge. Over the 340 px column: the track's channel count, OSC with its lamp (opens the settings), Settings. Column cards: **Sources** and **Speakers** (**Table** button, setup button, count menu, Edit/View switch), **Panning** (dials: room/pad size, outside rolloff, the plugin's own via `addPanningDial/addPanningButton`: DistPan "DBAP rolloff", "DBAP blur"; VecPan "Centre radius", "Place speakers on circle"; the virtual speaker menu), **Selection** (`SelectionPanel.*`, below).
  Under the pad are only the "Trond Lossius" link and the messages of loading and saving (5 s).
- **Hints and explanations** (spec `docs/superpowers/specs/2026-12-30-hints-settings-design.md`): for the main window a switch **Hints** (`LampButton`, state `showHints`, default off), in the lower left corner of the pad.
  On, the **Hints field** around it (`HintsPane`, `Hints.*`, blue-grey `colours::help*`, mouse passes through) grows upwards, the switch staying where it is, and lists the gestures for what is under the mouse on the pad (`FieldComponent::getHint()`; Cmd/Option, on Windows Ctrl/Alt). A new pad gesture must be added to the hint.
  On, resting on a control for 600 ms (`SpatialEditor::explain/hideExplanation`, `HelpOverlay`, `Help.*`) shows a card with its name and text and an outline round it: left of the column for the column's controls, under the header's buttons. A press takes it away.
  **A control's explanation is its tooltip** (there is no `TooltipWindow`; the name is `setHelpTitle`, its title or its text; `HelpProvider` for a part of a component, the pattern picture; plug-in columns use `SpeakerColumn::help`). Every new control needs one: the editor tests check it (`shared/tests/HelpChecks.h`).
- **View is read-only, not invisible**: a click on a source or speaker of a kind set to View selects it (Shift adds; a click on empty space lets go), so the Selection card shows its values; the fields, M, S and presets are disabled and the subject says "View only". It still can't be dragged, grouped or rotated (`SelectionPanel::isReadOnly()`).
- **Pattern picture** (`FieldComponent::hasPatternPictures()/getPatternPicture()`, `tlos::PatternPicture`): a plugin with directional patterns gets a top view of the selection's pattern and direction in the Selection card, beside Trim (and under it Polarity); dragging the picture round its middle turns the selection (yaw). None while the members' pattern, exponent, polarity or yaw differ.
- **Cmd+Shift drag on a single source or speaker** turns it, if its kind has an `isAngle` column (1 degree per px, up = counter-clockwise; readout "yaw"); it is selected by the drag.
- **Selection card** (`SelectionPanel.*`, `ScrubField` in `Controls.*`): follows `FieldComponent::getSelection()` (one kind at a time). Fields: X, Y, Spread (sources, `usesSpread()`), the plugin's `getSourceColumns/getSpeakerColumns` (ViMiC height, yaw, pitch, pattern; DistPan weight), Trim. One member: its values; several (group, selection): X and Y = centre of gravity,
  others = the common value or an en dash. Drag a field up/down (Shift = 10x finer, `onScrub` reports the distance from the press so back to 0 is back where it started), double-click = type (non-numbers ignored); X and Y move all members together (`clampTranslation`, the shape is kept), others change each member by the same amount (dragging) or set all (typing); angles wrap.
  Layout: values that belong together share one grey area: position (X, Y and the height, a column with the attribute "z", or Spread), pattern (in a plugin with pattern pictures, the other columns: ViMiC Yaw, Pitch, Pattern, Exponent) and level (Trim, and in other plugins their columns: DistPan Weight). Fields keep a third of the card (a quarter where four share a row). A choice column (`SpeakerColumn::isChoice`, ViMiC Polarity: Restricted / Bipolar) stands under Trim, beside the picture. **M** and **S** are small `LetterButton`s in the title line, red and amber when on (the same colours in the tables). A column with `presets` (ViMiC's Pattern: omnidirectional 1, subcardioid 0.7, cardioid 0.5, supercardioid 0.33, hypercardioid 0.3, figure-8 0) gets a chevron: a click on it or a right-click opens a menu of the names that sets all members (the number can still be dragged or typed; a value that is a preset shows its name in place of the title). Sensitivities: X, Y, Spread 1 px of the 700 px pad; Trim 0.1 dB; columns range/250. Each edit is one change gesture per parameter (one undo step). The position fields follow the coordinate mode: X and Y, or Azimuth (1 degree per px, wraps) and Distance (never below 0), of the centre of gravity for several; the last azimuth is kept for a position at the listener. Not yet: group name editing.
- Everything that is set once lives in the **settings window** (`SettingsWindow.*`: `SettingsContent` + `SettingsWindow`, native title bar, opened beside the plugin window, fixed size, close = hide; the editor owns the content, so its controls always exist):
  **Reset layout**, the plugin's own rows (`SpatialEditor::addSettingsRow`, ViMiC) and OSC (`OscSettingsPanel`). Edit / View per kind: a switch each. Defaults: sources Edit, speakers View. Stored in the plugin state as `editSources` / `editSpeakers`
  (not host parameters; the old single `editMode` property from earlier versions is still read) and queried with
  `canEditSources()` / `canEditSpeakers()`. A kind set to View can't be grabbed or moved in the editor, and "Reset layout" only resets kinds set to Edit (disabled if both are View).
  Host automation of the position parameters is unaffected.
- Spread: parameter `src<N>spread` (0..50 m, default 0, host-visible). `computeGains(layout, pos, spread)` (TriPan/core/SpeakerLayout)
  pans from the position plus 8 points on a circle of radius `spread` (rotated 22.5 deg, mirror-symmetric) and averages the
  squared gains (MDAP-like, constant power, continuous in position and spread; spread <= 0 = plain). The audio thread's
  gain cache key includes the spread. On the pad (`FieldComponent`): semi-transparent circle of radius spread, drawn under
  the sources; only the inner circle (`kSourceRadius` 9 px) is a mouse target. Option (Alt) + vertical
  drag from a source changes the spread (of its `movingSet`; with Cmd of the source alone, see the group modes below) relative to its value at the press (up = more, down = less, sideways ignored,
  limited to 0..50 m at every step so there is no dead zone), Option + double-click resets it. The mouse handlers
  delegate to `pressAt/dragTo/release/doubleClickAt` so tests need no real mouse events. Source XML has an optional `spread` attribute.
  `readNumber` in PositionIO rejects non-numeric attributes.
- Virtual (imaginary) speakers: `Triangulation(real, virtual)` triangulates real + virtual points (real first);
  `computeGains` splits the gain of a virtual point over its real neighbours with weights ~ 1/distance (unit L2 norm;
  `kDistanceExponent` in Triangulation.cpp; equidistant neighbours, e.g. a ring centre, still get equal shares)
  (`redistribution()`) and renormalises, so `SourceGains` can have up to 64 entries. `findVirtualSpeakers`
  (TriPan/core/VirtualSpeakers) returns `VirtualSpeaker {position, strength}`: one gap filler per angular gap (strength
  ramps 0..1 over 90..110 deg), a centre speaker for rings (soft ring tolerance 0.25 +-0.05, soft clearance), all
  scaled by an enclosure factor that fades from 1 at largest gap 160 deg to 0 at 180 deg (nothing if the listener,
  the origin, is not enclosed). Strengths < 1 are blended by `SpeakerLayout` (core): virtual speakers sorted by
  strength, nested layers (real + the j strongest), layer weights s_j - s_(j+1), gains = weighted sum, renormalised
  (continuous in the speaker positions, no state; up to 17 triangulations, ~0.5 ms/block worst case for 64
  sources). `LayoutExchange` hands the immutable `SpeakerLayout` to the audio thread (hazard pointer). The audio
  thread skips sources whose position and layout `id()` are unchanged. Processor mode Auto/Manual/Off
  (host parameters `virtualMode` (choice), `numVirtualSpeakers` and `vspk<N>x/y`, max 64, only in plugins created with `virtualSpeakerParameters`; manual ones have strength 1);
  Manual ones are edited on the pad (double-click add/delete, drag) when speakers are set to Edit. Face centres (automatic mode, listener-independent): every face of the Delaunay
  subdivision with 4+ (nearly) cocircular corners (grid cells, polygons, arcs) gets a virtual speaker, so no arbitrary diagonal decides the panning. Strength = 1 - smoothstep of the
  fourth point's deviation from the circle through three others (`VirtualSpeakerOptions::faceFullDeviation` 0.003 .. `faceZeroDeviation` 0.03, relative to the radius), min over a face; >= `faceSnapStrength` 0.999 snaps to 1;
  merged with listener-based ones within 1 % of the size. Partial strengths cost one nested layer each (about 50-80 ms layout build in a sloppy 8x8 grid, off the audio thread);
  `computeGains` evaluates a layer only inside the boxes where it differs from the previous one (`computeGainsReference` = every layer, for tests). `TriPanAudioProcessor::findAutomaticVirtualSpeakers` caches its last result.
- Source groups: `tlos::SourceGroups` (shared/core/Groups: group id per source, 0 = none, 1..32; groups of one are dissolved;
  `group()` merges touched groups whole and keeps the smallest id, `ungroup()` dissolves whole groups, `membersOf(source, activeCount)`;
  text form "0 0 1 1 ..." (64 numbers)) plus `clampTranslation` (rigid move limited to +-room half extent per axis, so the group slides along a wall),
  `clampSpreadChange` (common spread change limited to 0..50) and `convexHull` (for drawing). The assignment is kept in the host
  parameters `src<N>group` (0 = none, 1..32; `getSourceGroups/setSourceGroups`; the text form is only used to read old sessions). On the pad (`FieldComponent`): the selection is
  GUI state only (not saved). Click = select the source and its group; Shift-click toggles (with group); rectangle on empty space
  selects (Shift extends); dragging a selected source moves `movingSet()` (the selection, else its group) with offsets taken from
  the positions at the press (nothing stored, so automation/table edits/imports never desync a group). Drag modes are chosen from the
  modifiers at the press (`FieldComponent::dragModeFor`, at most two keys each, "group" = `movingSet`): none = move group; Cmd = move one;
  Option = spread of the group; Option+Cmd = spread of one; Option+Shift = scale (up = apart, `kScalePerPixel` 0.005 per px as exp, floor `kMinScale`
  5 %, cap `tlos::maxScaleFactor`); Cmd+Shift = rotate around the centroid (`kRotationPerPixel` 1 degree per px, up = counter-clockwise,
  `tlos::clampRotation` follows the angle in 1 degree steps and stops at the first violation so it can never tunnel through a forbidden
  range). Scale and rotation are relative to the press positions with a running factor/angle clamped at every step (no dead zone), need at least two
  sources (else nothing happens), and show a readout and the centre of gravity while dragging. Option / Option+Cmd double-click reset the spread
  of the group / the source. G / Shift+G, also Cmd+G / Cmd+Shift+G (Reaper keeps those; pad has
  keyboard focus; `keyPressed`), Group/Ungroup buttons in the header, Group column in the sources table, optional `group` attribute in source
  XML (an import where any entry has it replaces all groups). Groups and moving need sources on Edit; members above `numSources` keep
  their group but are ignored when moving. Drawing: every member takes the own colour of the lowest-numbered member (`FieldComponent::sourceColour(source, groups)`; ungrouping restores the individual colours), also for the ring, spread circle, links, widened hull band, "G<n>" tag and the table swatch.
- Speaker groups (microphone groups in ViMiC): the same `tlos::SourceGroups` class, a second instance with its own numbering, kept in the host parameters `spk<N>group` (0..32, after `spk<N>exclude`; `speakerGroupId`, `SpatialProcessor::getSpeakerGroups/setSpeakerGroups`).
  `FieldComponent` generalised its selection to one kind at a time: `getSelection()` holds sources, or speakers if `selectionHoldsSpeakers()` (`setSelection` = sources, `setSpeakerSelection`, `movingSet` / `movingSpeakerSet`; private helpers `canEdit/activeCount/isSelected/movingSetFor/groupsOf (ofSources)`).
  Press, drag (move, Cmd = one, Option+Shift scale, Cmd+Shift rotate) and release work on `! dragging->isVirtual` handles with the parameters of their kind; speakers have no spread (Option-drags on a speaker do nothing). The marquee takes the sources inside it if there are any, otherwise the speakers
  (Shift extends a selection of the same kind). Group / Ungroup and Cmd+G act on the kind the selection holds. Speaker groups are drawn as a band and "G<n>" tag in neutral grey (`colours::output`), selected speakers get a square outline. The speaker table has a Group column, speaker files an optional `group` attribute (same "any entry defines it for all" rule). Not in OSC (neither are the source groups).
  Rotating a group also turns the orientations: a `SpeakerColumn` with `isAngle` (ViMiC's yaw columns, for sources and microphones) gets the rotation angle added (wrapped into its range) inside the drag's change gesture.
- Level meters (the Show items "Speaker levels" and "Source levels", off by default): `SpatialProcessor::recordInputLevels/recordOutputLevels` (called at the start and end of `processBlock`, peak per channel into `std::atomic<float>`,
  real-time safe); the pad's 30 Hz timer reads and resets them (`takeInputPeak/takeOutputPeak`) and draws a ring around each speaker (output, filling clockwise from the top, with a peak-hold dot, 1 s) and a thinner ring around each source (input); two Show items, `showSpeakerLevels` / `showSourceLevels` (`setShowSpeakerLevels/setShowSourceLevels`), each off by default; speaker rings are green and source rings azure below -12 dB on a -60..0 dB scale (both, `kSourceMeterRangeDb` / `kSpeakerMeterRangeDb`; a meter that is off still empties the peaks; the amber and red marks stay at -12 and -3 dB)
  (green, amber above -12 dB, red above -3 dB; instant attack, 0.05 per tick fall). Not saved. Tests: `getSourceLevel/getSpeakerLevel`.
- **Test signal** (spec `docs/superpowers/specs/2026-12-30-test-signal-design.md`): `tlos::TestSignal` (shared/core: pink noise, -24 dBFS RMS, 0.7 s bursts and 0.3 s gaps, 10 ms fades; a copy gives the same samples, so both ends of a block can read one stretch). Every `processBlock` calls `beginTestSignal` first (source test: the inputs are faded out and the noise replaces that source) and `endTestSignal` when the outputs are done (speaker test: the noise goes to that output only, with its Trim, whatever mute, solo or exclude say). `setTestSignal/testAll` (message thread) hand over one atomic word. Never saved, not a parameter; stops when the editor closes or the channel goes out of use. UI: **T** in the Selection card (exactly one selected; works in View), "Test signal" in the pad's right-click menu, a violet ring on the pad and row tint in the tables, a **T** column (Test) in the table windows, usable in View, and **Test all** there (one pass in number order).
- Zoom (`FieldComponent::zoomIn/zoomOut/focus`, buttons in the header: magnifier out, Focus, magnifier in): the view is (centre, half extent); full view = +-room half extent (10 m by default)
  centred on 0. Zoom In steps by 1.5x down to +-2 m (centring on the speakers on the way to `fittedView()`, their bounding box, min +-2 m);
  Zoom Out steps back to the full view; Focus goes to `fittedView()` in one click. The view is fixed once set (it doesn't follow dragged
  speakers) and not saved. `toView/fromView` and the grid use it, so hit-testing and dragging work zoomed.
- Scalable GUI: all controls sit in `content`, laid out at the base size 1100x800 (`kBaseWidth/Height`, also
  the minimum window size) and scaled uniformly by a transform; the window has a fixed aspect ratio and
  grows up to 3x. Layout code (`layoutContent`) therefore works in base-size pixels. The window width is
  saved in the state (`windowWidth`; the `editorWidth` of the earlier portrait window is ignored) and restored. Tests check the mapping through the transform.
- Falloff region on the pad (all plugins, always shown, whatever the overlay toggle says): `FieldComponent::paintBackdrop()` (drawn just before `paintOverlay()`), with the shared helpers `paintFalloffRegion (g, hull)` (TriPan: hull of the real
  speakers; DistPan: hull of the included speakers) and `paintFalloffCircle (g, radius)` (VecPan: the reference circle). The region inside, where the level of a source does not fall off, is faintly tinted and outlined
  dashed (5 on, 4 off, 1.2 px, in neutral grey); nothing is drawn if the hull has no area (no falloff then). Speakers are grey squares with sharp corners (`kSpeakerSide`), sources are discs. Focus (a hovered, dragged or selected source with its group, or a hovered or dragged speaker) decides what is drawn in full: its links, the share arcs and (unless `highlightsFedSpeakers()` is false: DistPan, ViMiC) the lighter squares of the speakers it feeds; the other links are faint (none where `showsLinksAtRest()` is false: DistPan, ViMiC). A kind set to View recedes (speakers 65 %, sources 80 % alpha).
- Pad size and virtual speakers in the shared UI: `getPadSizeCaption()`, `getPadSizeTooltip()` and `getDisplaySectionTitle()` (default "Room size" / "Room"; ViMiC: "Pad size" / "Pad", because it has a room of its own with width, depth and height under Room and early reflections) name the dial that sets the pad extent (and, without outside rolloff, the card it is in). The virtual speaker menu in the speakers table window and the virtual speaker texts
  (tooltips, the import status) only exist for plugins with `supportsVirtualSpeakers()`.
- Per-speaker columns and wording: `SpatialProcessor::getSpeakerColumns()` (a vector, at most `kMaxSpeakerColumns` = 6; columns `PositionTable::extraColumn + k`; each one has a file attribute, `idFor`, limits and decimals; all follow the "any entry defines it for all" rule; OSC `/speaker/N/<attribute>`),
  `getOutputNoun()` (editor, tables, pad, host parameter names via `PluginParameters::outputNoun`), `usesSpread()`, `usesOutsideRolloff()`, and `layoutWasReset (sources, speakers)` (called at the end of `resetLayoutToRings`, also at first run). Up to 20 two-part OSC addresses from `getOscParameters()`.
- Settings window tabs: `SettingsContent::addSection (title)` (`SpatialEditor::addSettingsSection`) starts a section of the plugin's own rows; the first call turns the window from the single column (Layout / OSC, as in TriPan, DistPan and VecPan) into **tabs**: one tab per section, then a last tab "Layout and OSC" (the reset button and OSC; the reset button is meant to move to a preset menu as "Default layout" once there are presets); the window is as tall as the tallest tab (ViMiC: about 480 px instead of 1400, so no scrolling), a viewport still scrolls if a window is taller than the screen.
  `getTabCount/getTabTitle/getActiveTab/setActiveTab/tabOf (component)` for the tests (only the active tab's controls are visible and laid out). Inside a tab the rows are in **groups** drawn as cards like the main window's column (`SettingsContent::addGroup` / `SpatialEditor::addSettingsGroup (title)`: a card with a small-caps title over the rows that follow; `layoutTab` works out rows and cards, `paint` draws them; the last tab has the groups Layout and OSC; the window is 504 px wide, ViMiC's tallest tab about 650 px). ViMiC's groups: Sound = Distance, Levels, Delay; Room = Reflections, Walls. ViMiC's tabs: Sound (distance law, exponents, polarity, gains, then the delay: two switches "Delays are" Relative / Absolute and "Changes are" Smooth / Cross-fade that drive the hidden `delayMode` menu, fade, temperature), Room (reflection gains, threshold, air, crossovers, absorption panel). Of the distance law's two settings only the one of the chosen law is enabled (`updateFadeSliders`, with the fade sliders and the switches).
  **Hints in the other windows:** the settings window and both table windows have their own switch and state (`SpatialProcessor::HintsWindow`, state `showSettingsHints`, `showSourcesHints`, `showSpeakersHints`), in the lower left corner of a row of fixed height along the bottom (`HelpBar`, `Help.*`), so nothing moves when it is used. It explains the control under the mouse, in a table window also the column (`PositionTable::helpAt`). Sliders with the property `defaultValue` get a 1 px line across them there, and a disabled slider is faded as a whole (`LookAndFeel::drawLinearSlider`).
- Speaker action: `SpatialProcessor::getSpeakerAction()` (default none; `tlos::SpeakerAction{title, tooltip, run}`) is shown as a button above the table in the speakers table window (VecPan: "Place speakers on circle", also in its Panning card).
- Coordinates: host parameters, files and the pad are always Cartesian (x, y in metres). `SpatialProcessor::getCoordinateMode()` (Cartesian / Polar, session state `coordinateMode`, not a host parameter; the x,y / Polar switch in the header and the table windows;
  `defaultCoordinateMode()` is virtual so a plugin such as VBAP can start in Polar) only changes how the tables show and edit positions: the x / y columns become Azimuth (degrees, counter-clockwise from the front, wrapped to -180..180) and Distance (m),
  and an edit replaces that part of the current position and writes x and y in one gesture (a point at the origin has no azimuth: the table keeps the last one shown). The maths is `shared/core/.../Polar.h` (`toPolar`, `fromPolar`, `wrapAzimuth`; same convention as ADM-OSC).
  The pad follows the mode too: the hint strip shows the name and position of the handle under the mouse (`FieldComponent::positionText`, "x 1.20 m, y 3.40 m" or "azimuth 20.0°, distance 3.60 m"), and a label with the same text follows a source, speaker or virtual speaker while it is moved (not during spread, scale or rotate drags). The grid follows the mode: in Cartesian mode lines of constant x and y (labelled in metres along the bottom and left edges), in polar mode range rings (labelled on the front-right diagonal) with spokes every 30° and azimuth labels where they leave the pad, centred on the listener; the mode is part of the repaint hash.
  Position files may give `az` and `dist` instead of `x` and `y` (`x`/`y` win if both are there); exports always write x and y.
- Table cells scrub: a drag up or down on a number cell changes it (`PositionTable::beginScrub/scrubTo/endScrub`, one change gesture per drag; step per pixel `getScrubStep`: 0.05 m, azimuth 1 degree, trim 0.1 dB, the plugin's own columns a 200th of the range; Shift = a tenth), a double-click types. Angle columns (`isAngle`) wrap round, others are limited.
  Dials in the cells: `SpeakerColumn::isAngle` (yaw) and, in polar mode, the azimuth draw a direction dial (up = front, counter-clockwise to the left), `isElevation` (ViMiC pitch) an elevation dial (right = level, up = positive); `SpeakerColumn::presets` (ViMiC pattern) give a chevron and a right-click menu of named values (`setPreset`); a pattern column has a small top view drawn by `SpatialProcessor::getPatternOutline()`. Number cells have the same up/down arrows as the Selection fields.
  Headers are right-aligned like the numbers (`LookAndFeel::drawTableHeaderColumn`, the check box columns are centred via the header property `centredColumns`). The header inset per column (`inset<id>` property) keeps headers ending where the numbers end.
- Table windows (`shared/ui/.../PositionTableWindow.*`): the "Table" button in the header of the Sources and Speakers cards (`getTableButton`)
  opens a `PositionTableWindow` (native title bar, always on top so it is in front of the host's floating plug-in window, owned by the editor, close = hide, and the menu item toggles it; opened beside the plug-in window, right if the screen has room, else left, else centred over it: `chooseBesidePosition`). Sources: table of
  x, y, spread for the sources in use; speakers: x, y for the speakers in use, plus a second table to the right with
  the manual virtual speakers while `canEditVirtualSpeakers()` (mode Manual and speakers on Edit). Top row: title, count
  menu (the same parameter as in the main window), in the speakers window the Auto/Manual/Off menu, an Edit/View switch (the same setting as in the main window) and the x,y / Polar switch; the controls take a second row where one would be wider than the table. The window content has a 1 px grey edge. Cells are
  edited by a click, Return commits; non-numbers are rejected, values are limited to +-100 m, the parameter range (spread 0..50) and go
  through the parameters with change gestures. A table of a kind set to View is locked: values muted, no drags, typing, menus or check boxes (loading a setup or file still works).
  Width is fixed to what the content needs (changes when the virtual table appears), height is resizable between 4 rows
  and all rows (limited to the screen; the limits include the native title bar); the `TableListBox` header stays put
  and the rows scroll. A 10 Hz timer follows parameter changes; a cell being edited is not overwritten.
- Export/import (`shared/ui/.../PositionIO.*`, "Load file…" / "Save current setup…" in the setup menu; "import" and "export" below are those): separate XML files for sources
  (`<TriPanSources version="1" count="n"><Source index="1" x=".." y=".."/>`) and speakers
  (`<TriPanSpeakers virtual="auto|manual|off">/<Speaker>`, plus `<VirtualSpeaker>` children when manual; an import
  without the `virtual` attribute leaves the virtual setting alone, an unknown value fails the import; manual lists are
  capped at 64 and clamped; `setVirtualLayout` applies mode + list without copying the automatic speakers). Export writes the channels in use, coordinates rounded to 3 decimals and left-padded to a fixed width (columns align; import ignores the spaces); import validates the whole file
  first, writes every valid entry (index 1..64, clamped to +-100 m). Speaker imports set `numSpeakers` to the highest
  index in the file if the track has that many outputs (else unchanged); source imports never change `numSources`.
  Import and export are always enabled, in Edit and in View (View only locks dragging and reset). The file dialogs
  (async `juce::FileChooser`) are not exercised by tests, only `exportPositionsTo/importPositionsFrom`.
- **Setups and labels** (spec `docs/superpowers/specs/2026-12-30-setups-design.md`): the XML files in `layouts/speakers/` (TlosUI) and `layouts/microphones/` (ViMiC) are compiled in with `juce_add_binary_data`; optional root attributes `name` (menu text) and `order`, optional `label` per channel.
  `tlos::setups` (`Setups.*`) reads them; `SpatialProcessor::getSetups/applySetup/getSetupName/applySourceRing/applyFrontArc` (`SpatialProcessorSetups.cpp`), virtuals `getOutputSetupTexts`, `getDefaultOutputSetup`, `getSourceSetupScale`; menu in `SpatialEditorSetups.cpp` (`createSetupMenu/chooseSetupItem/showSetupMenu`), also opened from the table windows.
  The menu is one flat list, fewest channels first, the count in the margin (`SetupRow`); too large ones are dimmed at the end. Every popup menu needs `setLookAndFeel` or it gets JUCE's default colours.
  `io::loadSetup` differs from `load()`: speaker files also place sources (LFE muted), and exclusions and per-channel columns the file does not give are reset. Labels are state properties `sourceLabels` / `speakerLabels` (not host parameters).
  A new instance gets a default per channel count and follows the track (`followChannelCount`, state `speakerDefaultFor` etc.) while a signature of all 64 channels (positions, columns, exclusions, labels) is unchanged; sessions without the marker are never moved. Rings from `resetLayoutToRings` carry no marker.
  Tests that need rings call `resetLayoutToRings()` after `prepareToPlay`. User setups: `getSetupFolder()`.
- `layouts/speakers/*.xml`: speaker layouts (quad, 5.1 and 7.1 with the LFE as channel 4, placed at (0, 2.5) and `excluded="1"`, hexagon x2, octagon x2, grids 3x3/4x4/8x8, 8x2 corridor, random; the `-virtual-centres` ones have manual virtual speakers at the cell centres, `virtual="manual"`), generated by
  `scripts/make_speaker_presets.py` (regenerate rather than hand-edit). `ProcessorTests` imports each one
  (the "speaker layouts" folder is passed as an argument by ctest) and checks geometry and constant power.
- `numSources` / `numSpeakers` (int, 1..64, default 64): how many of the track's channels are used.
  The host range is fixed; the effective count is clamped to the track's channel count
  (`getActiveSources/Speakers`). Unused sources are silent, unused speakers are left out of the
  triangulation. The GUI shows them at the top with their maximum set to the channel count.
- Parameter order (as listed by hosts, set by `tlos::params::createLayout(withVirtualSpeakers, PluginParameters)`; also parameter *groups* for hosts that show a tree): **Global** first: Number of Sources, Number of Speakers,
  `outsideRolloff`, (virtual: `virtualMode`, `numVirtualSpeakers`), then the plugin's own global ones (DistPan: `rolloff`, `blur`); then **Sources** (one subgroup per source: x, y, spread, trim, mute, solo, group), **Speakers** (one subgroup per speaker: x, y,
  trim, mute, solo, exclude, group, then the plugin's per-speaker values, DistPan: `spk<N>weight`), and last **Virtual Speakers** (x, y each). A plugin passes `tlos::params::PluginParameters{global, perSpeaker}` to the `SpatialProcessor` constructor
  (`perSpeaker` = k parameters per speaker, 64*k in all, in speaker order). Global parameters always go in front, so they are easy to find among ~1000 parameters. `ProcessorTests` checks the order and the groups.
- **Everything a user can change is a host parameter, so the host's undo (and automation) covers it**: positions, spread, trim, mute, solo, source group, speaker exclude, the virtual speaker mode, number and positions,
  the outside rolloff, the plugin's own. Only settings that are not edits of the sound stay in the session state (Edit/View modes, editor width, room size, OSC settings). `SpatialProcessor::writeParameters` writes only the values that
  differ, with all change gestures begun together and ended together, so one editor action is one undo step (`setSourceGroups`, `setSpeakerExcluded`, `setManualVirtualSpeakers`, `setVirtualLayout`); a drag passes `ownGesture = false`
  and has its own `begin/endVirtualSpeakerGesture`. `migrateLegacyState()` (called by `setStateInformation`) moves the old state properties `sourceGroups`, `excludedSpeakers`, `virtualMode`, `manualVirtual` into the parameters and removes
  them. Values are floats now (a typed 0.5 comes back as 0.50000003): compare with a tolerance. The parameter order is described above (global parameters first).
- Trim, mute, solo, exclude (both plugins; `shared/ui` + the processors): per source and per speaker the host parameters `src<N>trim|mute|solo` and `spk<N>trim|mute|solo` (trim -60..+12 dB default 0,
  mute/solo are bools; about 970 host parameters in TriPan, 900 in DistPan, in all). `SpatialProcessor::getChannelGains` turns them into linear gains per block (mute wins over solo; sources and speakers solo separately;
  channels not in use get 0); the processors multiply them into their per-block gain ramps (source gain x speaker gain on top of the *cached pure panning gains*, so a switch never invalidates the cache and
  gets a linear ramp, no click). **Mute** silences an output but its share is lost (the others keep their levels); **Exclude** (speakers only, host parameter `spk<N>exclude`; older sessions kept it in the state as `excludedSpeakers`, migrated on load; not a host parameter)
  removes the speaker from the panning: `getIncludedSpeakers()` gives positions + `channelOf`, the layout/DBAP/hull/automatic virtual speakers are built from those only, and gains are mapped back to
  output channels (TriPan: `LayoutSnapshot{layout, channelOf}`; DistPan: `SpeakerSet::channelOf`). Excluding everything gives silence. UI: Trim/Mute/Solo(/Excl.) columns in the tables (check boxes), right-click menu on the pad
  (Mute, Solo, Exclude; works in View mode too; `toggleMute/toggleSolo/toggleExclude`), dimmed + M/S badge, hollow struck-through excluded speakers, links scaled by the gains. Files: optional `trim`, `mute`, `solo`
  (and `excluded` on speakers); written for every entry once any entry has a non-default value; an import where any entry has an attribute defines it for every channel (others default), like `group`.
  A per-speaker delay was considered and deliberately not implemented.
- OSC (`shared/ui/.../OscControl.*`, `OscSettingsPanel.*`, `juce_osc`): `SpatialProcessor` owns an `OscControl` (message thread); settings (`oscReceive/Port`, `oscSend/Host/Port`, `oscFormat`) are session state,
  all off by default (port binding is per instance). Incoming: `handleMessage` (the receiver uses the message-loop callback) applies own addresses (`/source/N/xy|x|y|spread|trim|mute|solo`, `/speaker/N/...|exclude|<column attribute>`,
  `/room/size`, `/outside/rolloff`, `/sources|speakers/count`, plugin extras from `getOscParameters()`, `/dump`) and ADM-OSC objects (`/adm/obj/N/xyz|xy|x|y|z|aed|azim|elev|dist|gain|mute`; normalised = fraction of the room half
  extent; azimuth counter-clockwise from the front, x = -d sin(az), y = d cos(az), elevation scales d by cos(elev)); each set runs in a change gesture; values are limited to the parameter ranges; non-finite or wrong arguments are rejected
  (`handleMessage` returns false). Outgoing: a 30 Hz timer (`sendChanges`) compares with the last sent values per address (`Slot`) and sends changes only (everything on start, on `/dump` and after a target change), in the own form,
  ADM-OSC form (sources: xyz normalised, linear gain, mute) or both; `setSendHook` redirects to a callback for tests. The loopback test needs `JUCE_MODAL_LOOPS_PERMITTED=1` on the test target (it runs the message loop). Untested: sandboxed hosts
  (an AU in a sandbox needs the network server entitlement to listen).
- Falloff outside the layout (both plugins; host parameter `outsideRolloff`, 0..24 dB, **default 6 dB**, shared dial in the Panning card): the level of a source outside the speakers is scaled by
  `tlos::outsideFactor(d, rolloffDb) = (1 + d / 1 m)^(-rolloffDb / 6.0206)`, d = distance to the convex hull of the real speakers (`tlos::Hull`, built off the audio thread and
  stored with the snapshot: `SpeakerLayout::hull()` in TriPan, `SpeakerSet::hull` in DistPan). Factor 1 inside and on the boundary (continuous), 0 dB = off (bit-identical to before),
  and no falloff at all if the hull has no area (fewer than 3 speakers or collinear: a stereo pair must keep its level). TriPan applies it to each of the 9 spread positions before the squared
  gains are averaged (`tripan::computeGains(layout, pos, spread, outsideRolloffDb)`); DistPan applies it to the centre only (`distpan::computeGains(speakers, hull, ...)`; spread acts through the blur).
  Power is therefore no longer 1 outside the layout. The processors' gain cache keys include the setting. Tests that check constant power with sources outside the speakers set the parameter to 0.
- Parameters (shared/ui/include/tlos/Parameters.h): `src<N>x/y` and `spk<N>x/y`, N = 1..64, metres, range ±100 (so hosts show real metres), +y front. The **room** (session state `roomHalfExtent`, 2..100 m, default 10, `getRoomHalfExtent()`, dial in the Panning card) is what the pad shows, where dragged things stop and the group/scale/rotate limit; the default rings scale with it (speakers on half, sources on a quarter). Positions beyond the room are possible from tables, files and the host.
  Speaker changes are picked up by a 30 Hz message-thread timer (`refreshTriangulation`), which
  publishes an immutable Triangulation through `TriangulationExchange` (hazard-pointer handover).
  processBlock computes per-source gains each block and ramps linearly from the previous block's gains.
- First run only (flag `layoutInitialised` in saved state): active channels get default rings.
- Editor: `shared/ui/.../FieldComponent.*` (with TriPan's `TriPan/Source/TriPanField.*`) draws the plane (the room, ±10 m by default), triangulation, source-to-speaker links
  and drags handles through the parameters (with change gestures). `TriPan/tests/EditorTests.cpp` tests
  hit-testing/dragging/groups and, given a path argument, writes a PNG snapshot Claude can look at:
  `build/TriPan/Debug/TriPanEditorTests /path/out.png` (Xcode) or `build/TriPan/TriPanEditorTests` (Ninja).
- `TriPan/tests/ProcessorTests.cpp` drives the processor offline (energy conservation, locality, state, 64x64).
- Edge cases handled and tested in M2: source outside the convex hull (TriPan: project to nearest hull edge, then the level falls off, see above),
  fewer than 3 speakers, collinear speakers, coincident points.
- Claude cannot listen or drive a DAW: prefer numerical tests in `tests/` folders, and ask the user for
  host checks (Reaper, Pro Tools, Windows).

## Milestones
M1 skeleton (pass-through, 64-ch layouts) · M2 SpatialCore + tests · M3 processor wiring ·
M4 2D editor · M5 state, pluginval, 64x64 stress · M6 AAX + Windows CI · M7 signing/notarization.

## Licence
AGPLv3 (see LICENSE), because JUCE is used under AGPLv3 and the combined binary must follow it. Every source file carries an SPDX header (`SPDX-FileCopyrightText`, `SPDX-License-Identifier: AGPL-3.0-or-later`); add it to new files. No copy protection.
