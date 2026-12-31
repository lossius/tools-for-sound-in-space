# Hints and Settings

Step 3 of the improvements from [the feedback log](../../feedback.md). It applies to all four plug-ins.

## Why

A newcomer should be able to work out any control without a manual, and the window should be quiet once they
have. Today there are two hint surfaces that look unrelated (a blue pane in the pad and a plain line under it),
the switch is far from the pane, the Selection card explains dragging but not what a value means, and the
explanations written for the Settings window never appear.

## One switch

**Hints** is one switch (the existing `showHints` state, default **off**). On gives help, off gives none: no
pane, no cards, no Settings explanations and no tooltips on buttons and menus.

## The Hints field in the pad

- Off: a small blue field, "○ Hints", in the lower-left corner of the pad.
- On: the field grows **upwards** from there. The "● Hints" row stays at the bottom of it, in exactly the same
  place and size, so switching on and off is the same click. The hints stand above it.
- Only the Hints row takes the mouse. The rest lets it through, so sources and speakers under it can still be grabbed.
- It shows the mouse and key interactions for what is under the mouse on the pad, with its name, group and
  position, as the pane does today. When the mouse is not over the pad it shows the pad's general gestures, and
  never anything about the right-hand column.
- A gesture that starts on the Hints row switches Hints; it does not draw a selection box or add a virtual speaker.

## The line under the pad

The hint line is removed. "Trond Lossius" stays at the left. The short messages after loading or saving a setup
appear beside the link for five seconds, as today.

## Explanations for controls

With Hints on, resting the mouse on a control outside the pad for about 0.6 s shows a blue card: the control's
name and a sentence or two on what it does or means.

- Controls in the right-hand column (cards, dials, menus, Selection values, M and S, the pattern picture): the
  card stands **just left of the column**, level with the control, over the edge of the pad. It never covers
  another control.
- Controls in the header over the pad: the card stands just under them.
- The card describes the control. It mentions a mouse action only where nothing on screen suggests it (turning
  the pattern picture).
- It goes away when the mouse leaves the control or presses it, and never takes the mouse.
- Plug-in specific values (ViMiC height, yaw, pitch, pattern, exponent, polarity; DistPan weight) get their
  text from the plug-in; nothing plug-in specific goes into `shared/`.

## Settings window

- A blue field along the bottom of the window explains the setting under the mouse (name and text). Its height
  is fixed, so the window does not jump; it is empty when nothing is hovered. With Hints off the field is not there
  and the window is that much shorter.
- Every setting with a control has a text, in all tabs and in OSC.
- Every slider has a small mark at its default value, with Hints on or off.

## Not included

The table windows, translation of the texts, and a printed manual.

## Approaches considered

1. **Keep the line under the pad**, blue like the pane, blank over things that can't be operated. Costs no pad
   space, but leaves two surfaces.
2. **Drop the line; explanations in the pad field too.** One place, but the eyes travel from the top right to
   the bottom left to read about a button.
3. **Drop the line; explanations in a card beside the column** (chosen). One switch, one look, help close to
   what it is about, and no permanent space, which ViMiC's Selection card does not have.

With the line gone and Hints off, hovering a source no longer names it or gives its position; the Selection card
does that after a click.

## Left to the implementation

Exact card size and delay, the wording of the texts (to be reviewed in the built plug-ins), and how a control
carries its text (a property or the existing tooltip string).

## Changes after trying it

- The Settings window and the two table windows have **their own** Hints switches, so that help can be switched on
  where it is wanted. The explanation sits in a row of fixed height along the bottom, the switch in its lower left corner.
- The table windows explain their controls and columns.
- The default mark is a 1 px line across the slider; a disabled slider is faded as a whole.
