# ADR 0002: UUIDs and identity

- Status: accepted (P0)
- Date: 2026-12-25

## Context

PLC data is referenced across the model, placements on folios, templates,
reports and later imports/exports. Qt/QElectroTech already use `QUuid` for
elements, terminals and conductors. Identity must survive save/load, undo
and rename, but a copied object must not share identity with its source.

## Decision

- Every persistent object of the new PLC model has a `QUuid` stored in its
  XML `uuid` attribute in the usual QElectroTech brace form.
- The object UUID is created once at construction and stays unchanged
  across editing, renaming, undo/redo and save/load.
- Copying an object (duplicate, copy/paste, macro copy, import creating new
  objects) creates fresh UUIDs for the copied objects. A catalog snapshot
  keeps the catalog id/version as separate fields.
- References in placements, associations and XML are always by UUID.
- Where a definition is generated from a model object, derived ids (for
  example the UUID of a generated terminal inside an embedded `.elmt`) are
  UUIDv5 values derived from the definition UUID and a stable local key.
  That keeps a regenerated definition deterministic without making it a
  model object.
- UUIDs are never used as user-visible labels; missing/duplicate UUIDs on
  read get a repaired identity with a warning, without touching old
  projects that contain no new PLC data.

## Consequences

- Tests check UUID stability over save/load and undo/redo, and fresh UUIDs
  on copy.
- Deleting a model object leaves references unresolved; consumers must
  handle unknown UUIDs and report orphans.
