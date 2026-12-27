@page adr_button_groups Radio buttons and button groups

**Status:** accepted.

## Context

Checkboxes and radio buttons share a glyph, caption, checked state, keyboard/mouse activation, and typed toggle
notification, but differ in exclusivity: a radio button belongs to an exclusive choice set. The UI layer keeps
containers layout-only and widget relationships non-owning, so exclusivity should not be woven into `Container` or
built into a widget's host ownership.

`FocusGroup` already expresses a non-owning set of widgets that takes one Tab stop, and `MenuBar` uses it while
handling arrow movement itself.

## Decision

Extract the shared checkable-button behavior into `ToggleButton`, with `Checkbox` and `RadioButton` supplying their
glyph/role choices and activation policy. `RadioButton` refuses to unselect itself by user input.

`ButtonGroup` is a non-visual, non-owning coordinator built on `FocusGroup`. It stores weak button references, keeps
at most one member checked, moves focus and selection with arrow keys (wrapping), and makes the members one Tab stop.
`select()`, `clearSelection()`, and programmatic `checked()` are silent; user selection emits
`ToggleEvent{false}` on the previously selected button and `ToggleEvent{true}` on the newly selected button, and only
the newly selected button triggers its actions.

## Consequences

- Radio buttons can be laid out by any Box/application layout; the group never participates in layout or ownership.
- Tab traversal reuses `FocusGroup`; arrow navigation scans the group's members and skips members that cannot take
  focus. Destroying either a button or the group is safe through weak references.
- Handlers on both the old and new radio observe a user selection; programmatic selection does not fire events or
  actions.
- `UiStyle` gains `radioButton` glyphs and `ColorStyle` gains `radio` state roles; default checkbox and radio colors
  use the same focus tint convention.
