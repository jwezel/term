@page adr_demo_and_docs The demo and documentation conventions

**Status:** accepted.

## Context

The library needs a working showcase and documentation that stays next to the code it describes.

## Decision

The demo is the showcase: line edits, drop-downs, lists, tables, layouts, menus, a text area for notes, modal notices,
and a modal widget showcase window opened from the File menu (`Ctrl-N`). The showcase fits the declared minimum
terminal size (70x24) at 66x24 and uses a `TabView` with `Basics`, `Input`, `Choices`, `Data`, `Tree`, `Layout`,
and `Menus` pages showing the widgets and useful variants of each category; the Close footer stays outside the
tabs. API contracts
live beside declarations in public headers; tutorials, rationale, and workflows live as Markdown
under `docs/`. Doxygen generates the manual and API reference, and remains optional in Meson when Doxygen is absent. The
README keeps a very short, complete, compiled quick-start followed by a screenshot from the running program, with the
source in `examples/quick_start/quick_start.cc`.

## Consequences

- The demo exercises the public API rather than private shortcuts.
- Documentation changes do not require a Doxygen installation to be reviewed, but the docs target must stay clean.
- The README teaser cannot drift from a compiled example.
