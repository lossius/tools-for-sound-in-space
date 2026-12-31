# GUI style guide, Tools for Sound in Space

For every plug-in in the package. TriPan is designed first and supplies the examples; DistPan and VecPan follow it.
ViMiC takes the shared colours and controls, and gets its own design round later.

Mockups: <https://claude.ai/artifact/YXPqsdChvGUj2oBge3Ms5u> (private). The approved board is
"A6 · ⋯ menu". "A3 · Hint states" shows the Hints pane, "A3 · Table window" the tables. The other boards are
earlier studies.

The guide follows that of Tools for Shaping Sound (`docs/design/GUI.md` there), so that the two families look related.

**Status:** implemented in `shared/ui` for all four plug-ins (ViMiC has the shared look, its own design round is still
to come). Not yet judged in a host; see "Open points".

## Principles

- Near-black, neutral backgrounds. No blue or purple tint.
- Flat and 2D. No imitation hardware, textures, bevels, glows or lighting effects.
- Bright colour means **source**. Speakers, geometry and controls are neutral.
- A large, square pad shows what the plug-in is doing. The scene is authored in it as far as possible.
- No more on screen than needed. What is set once lives in a menu or in the settings window.

## Colour

| Name | Value | Use |
|---|---|---|
| Background | `#0c0c0d` | window |
| Panel | `#151517` | cards and the pad |
| Inset | `#1d1d20` | menus, segmented switches, header groups |
| Knob face | `#242428` | dials, pop-up menus, unused speakers |
| Selected | `#38383e` | chosen segment, open menu button, selected table row |
| Line | `#2a2a2e` | knob tracks, dividers |
| Grid | `#222226` | pad grid and rings |
| Geometry | `#3a3a41` | triangulation, speaker pairs, menu borders |
| Text | `#ececee` | values, titles |
| Muted | `#a2a2aa` | control names, grid labels, secondary text |
| Output | `#d6d6dc` | speakers that are fed, dial arcs of global settings |

- A selected state is a quiet raised grey with light text. It is never white: that dominates the window.
- A source has one colour, used for its dot, links, spread circle, share arcs, table marker and hint
  heading. A group takes the colour of its lowest-numbered source, as before. Speakers have no colour of their own, so a speaker group is drawn in neutral grey (the Output
  colour) with the same "G<n>" tag; selected speakers and sources get the same quiet outline.
- Colour is never the only carrier of a distinction: sources and speakers are numbered and differ in shape.

## Controls

- **Dial:** flat disc, one pointer, a 4 px arc from -135° to +135°. Value below the dial, name below the value.
  60 px in diameter. Dragged up or to the right to raise the value.
- **Menu:** for a count (sources, speakers) and for a choice that does not need to be seen at a glance
  (virtual speakers). A count menu offers only what fits the track.
- **Segmented switch:** for two or three choices that should be visible (Edit/View, x,y/Polar).
- **Header group:** related buttons on one rounded surface without outlines, 34 px high.
- **Card buttons:** at the top right of a Sources or Speakers card, one flat 13 px text button without a background until hovered: "Table" (opens or closes the table window). Loading and saving are in the setup menu.
- **Disabled:** grey arc and muted text. It stays in place, so the layout does not jump.
- **Type:** the system sans-serif. 22 px name, 13 px values, 12 px card titles in capitals with letter spacing,
  11 px control names.
- **Icons:** only where the picture cannot be mistaken (the magnifiers for zoom, four corners round a dot for Focus). Otherwise a word.

## Layout

Base size 1100 x 800, outer margin 24 px. The window keeps its proportions and scales as a whole. Cards have
12 px corners and 12 px padding, with 10 px between them.

```
 24 ┌ header over pad: 700 ───────────────────┐ 12 ┌ 340 ────────────────┐
    │ TriPan        [Show ⌄][x,y|Polar][…][…] │    │ 4 in · 9 out  OSC …  │  34 high
    ├─────────────────────────────────────────┤    ├──────────────────────┤  12
    │                                         │    │ SOURCES   Import Export Table │
    │                                         │    │ SPEAKERS  Import Export Table │
    │              pad, 700 x 700             │    │ PANNING              │
    │                                         │    │ SELECTION (rest)     │
    └─────────────────────────────────────────┘    └──────────────────────┘
      Trond Lossius   (load and save messages)
```

### Header

- The plug-in's name stands top left, the same in every plug-in.
- The pad's controls are grouped and **end at the pad's right edge**: **Show** menu (Triangles or the plug-in's
  own overlay, Links, Levels), **x, y / Polar**, **Group | Ungroup**, **zoom out | Focus | zoom in**.
- Over the column, one bar exactly as wide as the column: the track's channel count at the left; **OSC** with a
  lamp that shows whether it is on, and **Settings**, at the right.
- "Reset layout" moves to the settings window.

### Cards

- **Sources** and **Speakers:** title and the Table button; then the setup button across the card (the current setup, or "Custom";
  it opens the menu of setups); then the count menu and the Edit/View switch.
- **Panning:** room size, the dials of the panning method (TriPan: outside rolloff), and the virtual speaker menu.
- **Selection card:** related values share one grey area (position; pattern; level), fields keep their width, and M and S are small
  buttons in the title line (grey; red and amber when on). A choice (ViMiC polarity) stands under Trim beside the large pattern picture.
- **Selection:** takes the rest of the column. Title, what is selected ("Source 2", "Group G1, 3 sources") and the small M and S; then
  the fields, changed by dragging up or down (Shift = finer) or by typing after a double-click. For several members X and Y are the
  centre of gravity and a dash stands for values that differ. No hint text in the card.

Under the pad: "Trond Lossius", a small link to trondlossius.no, and beside it the messages of loading and saving (5 s).

## Pad

- Seen from above, front up; "FRONT" at the top. The grid follows the coordinate switch: straight lines in x, y,
  range rings and spokes in polar. Nothing else sits on the pad but the scene itself.
- **Speakers:** numbered **squares** with sharp corners (rounded ones were tried and judged too close to the discs), dark with a dim grey rim, never a source's colour
  or near white. Sources are discs, so the shape alone tells them apart.
- **Sources:** numbered discs in their colour, with a ring when selected. Spread is a faint circle.
- **Focus:** the pad shows the scene at rest and relationships only for what the user touches. The focus is a source
  (hovered, dragged or selected, with its group) or a hovered or dragged speaker. In focus: the links of the source in
  full (width follows the gain), the share arc on every speaker it feeds, and those speakers a little lighter (not in
  DistPan and ViMiC, where every source feeds every speaker); for a speaker: a link from every source that feeds it.
  At rest: very faint links in TriPan and VecPan, none in DistPan and ViMiC. Links can be switched off in the Show menu.
- **View:** a kind of handle set to View recedes (speakers to 65 %, sources to 80 %) and has no hover outline.
- **Triangulation:** thin grey lines. No triangle is tinted: the eye should go to the sources and speakers.
- While something is dragged, a label with its position follows it, as before.

All mouse and key gestures stay as they are: drag, Cmd, Option, Option+Shift, Cmd+Shift, double-click, right-click,
rectangle selection, G and Shift+G (also Cmd+G and Cmd+Shift+G where the host passes them on; Ctrl and Alt on Windows).

## Hints

One switch, **Hints** (lamp button, off by default, saved with the session), in the lower left corner of the pad. Off, it is a small blue-grey
field. On, the field grows upwards from the switch, which stays in place, and lists the gestures below; the tint (`colours::help`, border
`helpLine`, muted text `helpText`) reads as help and not as a control, and the mouse passes through it.

With Hints on, resting on a control for 0.6 s also shows a **card** in the same tint with its name and what it does, and a thin outline round the
control: just left of the column for the column's controls, under the buttons of the header. The settings window and the table windows have a
switch of their own in the lower left corner of a row of fixed height along the bottom, which explains what is under the mouse there. Sliders
carry a 1 px line across them at the default (always), and a slider that does nothing is faded as a whole. Cards say what a control does; they name a mouse
action only where nothing on screen suggests it.

The list follows the mouse. The heading says what is under the mouse, with its
position and group. Below, rows of **gesture** (as key caps) and **what it does**, in short groups with a muted
subheading and clear air above it.

Write for someone who has not read a manual: one line per gesture, the plain effect first, no jargon.

| Under the mouse | Group | Gesture | Text |
|---|---|---|---|
| Source | Move | Drag | Move it (and its group) |
| | | Cmd + Drag | Move this one only |
| | Shape · drag up or down | Option + Drag | Spread wider / narrower |
| | | Option + Shift + Drag | Group apart / together |
| | | Cmd + Shift + Drag | Rotate the group |
| | More | Option + Double-click | Reset spread |
| | | Right-click | Mute or solo |
| Speaker | Move | Drag | Move it (and its group; in View: "Set Speakers to Edit first") |
| | | Cmd + Drag | Move this one only |
| | Shape · drag up or down | Option + Shift + Drag | Group apart / together |
| | | Cmd + Shift + Drag | Rotate the group |
| | More | Right-click | Mute, solo or exclude |
| Empty pad | Select | Drag | Draw a box around sources or speakers |
| | | Shift + Click | Add or remove one |
| | Group the selection | Cmd + G | Group |
| | | Cmd + Shift + G | Ungroup |

With manual virtual speakers and speakers set to Edit, the empty pad also lists "Double-click: add a virtual
speaker", and a virtual speaker "Double-click: remove it".

## Table windows

Same colours and type as the main window. A title, the count menu, the setup button, Edit/View and the x,y/Polar switch over one table on a
panel, with a 1 px grey edge round the window; in View the table is muted and locked. Rows 34 px with thin dividers, numbers right-aligned, the source's colour beside its number, mute and solo
as small M and S toggles (red and amber when on), the selected row raised grey. Loading and saving are **not** here: they are in the setup menu.

## Implementing in JUCE

- One `juce::LookAndFeel` in `shared/ui` holds the colours, dial, switch, menu and type. Plug-ins do not set
  colours of their own.
- Copy it from Tools for Shaping Sound for now. Once it has settled here, and before the release, move the look
  and the common part of the two guides into a repository of its own, used by both as a submodule.
- The window is landscape, so a window width saved by an earlier version must be ignored.
- The editor tests write PNG snapshots; check every change of look against them.

## Open points

1. **Links:** to be judged by using the plug-in (they can be switched off in the Show menu).
2. **Source colours:** the present rule (golden-angle hues) also gives purples and pinks. Keep it, or leave that
   part of the colour circle out?
3. **Levels:** two Show items, one for speakers (green rings) and one for sources (azure rings), both going amber above -12 dB and red above -3 dB; the speaker scale is -36..0 dB, the source scale -60..0 dB, so that small differences between speakers show; a square frame for speakers was tried and judged noisy. Share arcs show only for what is in focus.
4. **Not mocked up:** the falloff region (proposed: neutral grey instead of blue), virtual, excluded and muted
   speakers, groups, the settings window and the right-click menu.
5. **Other plug-ins:** as built, DistPan's two dials and VecPan's centre radius are dials in the Panning card,
   "Place speakers on circle" is a button below them and "Speaker pairs" is in the Show menu. To be confirmed.
6. **ViMiC:** its own design round later.

## Test signal

Violet (`colours::testOn`) means the test signal: the **T** button beside M and S, a ring round the source or speaker it is on, and the tint
of its table row, where the **T** column lights too. **Test all** in a table window reads Stop while it runs.
