# GUI style guide, Tools for Sound in Space

For every plug-in in the package. TriPan is designed first and supplies the examples; DistPan and VecPan follow it.
ViMiC takes the shared colours and controls, and gets its own design round later.

Mockups: <https://claude.ai/artifact/YXPqsdChvGUj2oBge3Ms5u> (private). The approved board is
"A6 · ⋯ menu". "A3 · Hint states" shows the Hints pane, "A3 · Table window" the tables. The other boards are
earlier studies.

The guide follows that of Tools for Shaping Sound (`docs/design/GUI.md` there), so that the two families look related.

**Status:** the design is approved as mockups. Nothing is implemented yet.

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
- A source has one colour, used for its dot, links, spread circle, share arcs, triangle, table marker and hint
  heading. A group takes the colour of its lowest-numbered source, as before.
- Colour is never the only carrier of a distinction: sources and speakers are numbered and differ in shape.

## Controls

- **Dial:** flat disc, one pointer, a 4 px arc from -135° to +135°. Value below the dial, name below the value.
  60 px in diameter. Dragged up or to the right to raise the value.
- **Menu:** for a count (sources, speakers) and for a choice that does not need to be seen at a glance
  (virtual speakers). A count menu offers only what fits the track.
- **Segmented switch:** for two or three choices that should be visible (Edit/View, x,y/Polar).
- **Header group:** related buttons on one rounded surface without outlines, 34 px high.
- **⋯ menu:** at the top right of a card. Holds "Table…", a divider, "Import …" and "Export …".
- **Disabled:** grey arc and muted text. It stays in place, so the layout does not jump.
- **Type:** the system sans-serif. 18 px name, 13 px values, 12 px card titles in capitals with letter spacing,
  11 px control names.
- **Icons:** only where the picture cannot be mistaken (the magnifiers for zoom). Otherwise a word.

## Layout

Base size 1100 x 800, outer margin 24 px. The window keeps its proportions and scales as a whole. Cards have
12 px corners and 12 px padding, with 10 px between them.

```
 24 ┌ header over pad: 700 ───────────────────┐ 12 ┌ 340 ────────────────┐
    │ TriPan        [Show ⌄][x,y|Polar][…][…] │    │ 4 in · 9 out  OSC …  │  34 high
    ├─────────────────────────────────────────┤    ├──────────────────────┤  12
    │                                         │    │ SOURCES            ⋯ │
    │                                         │    │ SPEAKERS           ⋯ │
    │              pad, 700 x 700             │    │ PANNING              │
    │                                         │    │ HINTS (rest)         │
    └─────────────────────────────────────────┘    └──────────────────────┘
      Trond Lossius
```

### Header

- The plug-in's name stands top left, the same in every plug-in.
- The pad's controls are grouped and **end at the pad's right edge**: **Show** menu (Triangles or the plug-in's
  own overlay, Links, Levels), **x, y / Polar**, **Group | Ungroup**, **zoom out | in**.
- Over the column, one bar exactly as wide as the column: the track's channel count at the left; **OSC** with a
  lamp that shows whether it is on, and **Settings**, at the right.
- "Reset layout" moves to the settings window.

### Cards

- **Sources** and **Speakers:** title and ⋯ menu; then the count menu and the Edit/View switch.
- **Panning:** the dials of the panning method (TriPan: outside rolloff), room size, and the virtual speaker menu.
- **Hints:** takes the rest of the column.

"Trond Lossius" stands small in the bottom margin at the left, as a link to trondlossius.no. There are no other
links at the bottom.

## Pad

- Seen from above, front up. Range rings and a centre cross; "FRONT" at the top. Nothing sits on the pad but the
  scene itself.
- **Speakers:** numbered discs. Light when a source feeds them, dark when not. Around each, an arc divided by
  colour shows how much each source gives it.
- **Sources:** numbered discs in their colour, with a ring when selected. Spread is a faint circle.
- **Links:** from a source to the speakers it feeds; the width follows the gain.
- **Triangulation:** thin grey lines. The triangle a source is in is tinted and outlined in its colour
  (provisional, see below).
- While something is dragged, a label with its position follows it, as before.

All mouse and key gestures stay as they are: drag, Cmd, Option, Option+Shift, Cmd+Shift, double-click, right-click,
rectangle selection, Cmd+G and Cmd+Shift+G (Ctrl and Alt on Windows).

## Hints pane

It replaces the long tooltip over the pad, and follows the mouse. The heading says what is under the mouse, with its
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
| Speaker | Move | Drag | Move it (in View: "Set Speakers to Edit first") |
| | More | Right-click | Mute, solo or exclude |
| Empty pad | Select | Drag | Draw a box around sources |
| | | Shift + Click | Add or remove one |
| | Group the selection | Cmd + G | Group |
| | | Cmd + Shift + G | Ungroup |

With manual virtual speakers and speakers set to Edit, the empty pad also lists "Double-click: add a virtual
speaker", and a virtual speaker "Double-click: remove it".

## Table windows

Same colours and type as the main window. A title, the count menu and the x,y/Polar switch over one table on a
panel. Rows 34 px with thin dividers, numbers right-aligned, the source's colour beside its number, mute and solo
as small M and S toggles, the selected row raised grey. Import and export are **not** here: they are in the ⋯ menu.

## Implementing in JUCE

- One `juce::LookAndFeel` in `shared/ui` holds the colours, dial, switch, menu and type. Plug-ins do not set
  colours of their own.
- Copy it from Tools for Shaping Sound for now. Once it has settled here, and before the release, move the look
  and the common part of the two guides into a repository of its own, used by both as a submodule.
- The window is landscape, so a window width saved by an earlier version must be ignored.
- The editor tests write PNG snapshots; check every change of look against them.

## Open points

1. **Triangle colours:** to be judged by using the plug-in.
2. **Source colours:** the present rule (golden-angle hues) also gives purples and pinks. Keep it, or leave that
   part of the colour circle out?
3. **Levels and share arcs:** both are rings round a speaker. Proposed: the level ring outside the share arc.
4. **Not mocked up:** the falloff region (proposed: neutral grey instead of blue), virtual, excluded and muted
   speakers, the polar grid, groups, the settings window and the right-click menu.
5. **Other plug-ins:** DistPan's two extra dials and VecPan's centre radius, "Show pairs" and "Place speakers on
   circle" still need their places in the Panning card.
6. **ViMiC:** its own design round later.
