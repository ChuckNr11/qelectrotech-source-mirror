# ADR 0003: Display templates and bound items

- Status: accepted (P0)
- Date: 2026-12-25

## Context

PLC data can be shown as a table, a module card, a rack overview, exploded
channels or a summary. Drawing must not be baked into the model, and a
display needs real QElectroTech terminals so that conductors, terminal
strips, cross references and prints work like any other folio item.

## Decision

- **Model and display are separate.** A display template is declarative,
  versioned data. The first stage uses built-in templates with editable
  parameters, field bindings, formatters, filters and conditions, plus a
  form-based editor with live preview. There is no script language in
  templates.
- Templates are loaded from the user configuration directory
  (`QETApp::configDir()/plcdisplays/`) and optionally from the project.
  Built-in templates are read-only and can be duplicated.
- A placed representation is bound to model UUIDs and a template id/version.
  It stores no copied engineering fields.
- **Bound render item:** the persistent item is an `Element`-compatible
  graphics item whose definition is generated from the template and model
  data and embedded in the project. Its connection points are real
  `Terminal` objects created from `<terminal>` entries in that definition.
  The same definition is used for the cached `QPicture` on the folio, for
  previews and for print/export; no second renderer paints a different
  result.
- **Optional `.elmt` export:** a generated definition can also be written
  as a regular `.elmt` file. That is a convenience export path, not the
  source of truth for a bound placement.
- P0 contains the technical spike for this decision:
  `PlcDisplayRenderer` turns a small module-card description into a valid
  element definition (drawing parts and `<terminal>` entries with derived
  UUIDs), and `PlcBoundElement` is a real `Element` created from that
  definition. The spike proves painting, real conductors on the terminals
  and `.elmt` export. It does not yet implement the template language or
  persistence; those belong to P1/P5/P6.

## Consequences

- P5 builds the template engine and editor on the same definition
  generation path.
- P6 replaces the spike input with model/template data and persists
  placements as references.
- If embedding generated definitions proves unsuitable at scale, the
  fallback is exporting static `.elmt` files, as agreed in the plan.
