# ADR 0004: Legacy PLC bridge

- Status: accepted (P0)
- Date: 2026-12-25

## Context

The existing PLC support (`ElementData::PLC`, `PlcMasterData`, `PlcIO`,
`PLCSlave`, PLC tables in the element editor, PLC actions, the SQLite views
`qet_plc_io` and `qet_plc_list`) is in use. Users have projects with those
cards. Rewriting or migrating them silently would risk data loss and
broken drawings.

## Decision

- The legacy PLC implementation stays unchanged and usable. The new
  subsystem never writes back into legacy fields, XML blocks or views.
- Old projects keep opening, saving and looking unchanged. Projects
  without `<plc_manager>` receive no new block, no activation marker and
  no XML change.
- There is no automatic migration when opening or saving a legacy PLC
  card.
- A later explicit legacy bridge (P16) reads legacy PLC cards and creates
  new model objects **by copying**. The old card stays untouched and
  functional; optional linking is additive.
- The new subsystem uses its own XML element (`<plc_manager>`) and its own
  database tables/views with new names. Existing view names are not
  reused or altered.
- The PLC menu and PLC Navigator dock are available, but a project only
  uses the new model when it actually contains `<plc_manager>` data.

## Consequences

- Tests for P1 and later assert that a project without new PLC data is
  byte-for-byte unchanged after open/save, and that old PLC tests keep
  passing.
- The legacy bridge is scheduled separately in P16 and requires its own
  non-destructive copy tests.
