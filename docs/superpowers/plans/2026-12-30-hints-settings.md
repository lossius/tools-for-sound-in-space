# Hints and Settings Implementation Plan

> **For agentic workers:** built in one session with superpowers:executing-plans.

**Goal:** One Hints switch in the pad, explanation cards beside the controls, an explanation field and default
marks in Settings.

**Architecture:** A control carries its explanation as its tooltip string (title from a property, its title or
its text). `tlos::findHelp()` reads it, so the main window's cards and the Settings field share one source. The
JUCE `TooltipWindow` is removed.

**Spec:** `docs/superpowers/specs/2026-12-30-hints-settings-design.md`

## Global Constraints

C++20/JUCE; Doxygen on everything; SPDX headers; nothing plug-in specific in `shared/`; plug-ins set no colours.

## Review Focus

- Hints off: no card, no field in Settings, whatever the mouse does.
- A press or drag on a control takes the card away and it does not come back until the mouse leaves.
- A card near the top or bottom of the column stays inside the window.
- The collapsed field must not swallow pad gestures outside itself.
- Switching Hints while the Settings window is open resizes it.

## Tasks

1. **Pad field** (`Hints.*`, `SpatialEditor.*`): `HintsPane::setExpanded(bool)`; the field is always visible in
   the pad's lower-left corner, the `Hints` button stays at the same bounds, the pane grows upwards. Remove
   `HintStrip`; a status label beside the author link. Test: button bounds equal on and off; pane bottom equal;
   collapsed pane is button-sized.
2. **Cards** (new `Help.h/.cpp`): `struct Help { juce::Component* component; juce::Rectangle<int> area; juce::String title, text; }`,
   `void setHelpTitle(juce::Component&, const juce::String&)`, `Help findHelp(juce::Component*, juce::Point<int>, const juce::Component* root)`,
   `class HelpProvider` (parts of a component, the pattern picture), `class HelpOverlay` (card and outline).
   `SpatialEditor::explain(juce::Component*)` / `hideExplanation()`; delay 600 ms. Tests: left of the column,
   under the header, nothing with Hints off, inside the window.
3. **Settings** (`SettingsWindow.*`, `LookAndFeel.*`): explanation field (hidden with Hints off), captions
   explain like their controls, `defaultValue` slider property drawn as a mark.
4. **Texts**: every button, menu, slider and value field; `SpeakerColumn::help` filled by ViMiC and DistPan.
   Test in each plug-in: every visible control has a text.
5. **Docs** (`CLAUDE.md`, `docs/design/GUI.md`, `README.md`, feedback log), full tests, snapshots, Release build.
