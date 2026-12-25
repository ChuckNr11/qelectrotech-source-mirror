# ADR 0001: Data model and project XML

- Status: accepted (P0)
- Date: 2026-12-25

## Context

QElectroTech already has a small PLC model on `ElementData` (`PLC`,
`PlcMasterData`, `PlcIO`, `PLCSlave`). It is tied to placed symbols and is
not suitable for a project-wide station/device/module/channel structure,
address management, catalogs or display templates. Existing projects must
stay unchanged.

## Decision

The new PLC management is an independent subsystem under
`sources/plcmanager/`. Its model holds project data and references only; how
something is drawn lives in placement records and display templates.

The model hierarchy is:

- `PlcManager` – project root, storage of all new PLC objects.
- `PlcStation` – plant / configuration unit.
- `PlcDevice` – CPU, rack, remote I/O station or similar. It has an
  optional parent and an address-space owner (normally the CPU).
- `PlcModule` – module/card in a device, with position and an optional
  catalog reference plus a snapshot of the module data.
- `PlcChannel` – channel with number, direction, signal kind, data type,
  raw address, optional parsed address (bit offset/length), tag, function
  text, comment and optional scaling/unit.
- `PlcPlacement` – placement of a representation (overview, module card,
  channel exploded, ...) on a folio. Placements refer to model UUIDs and a
  template id/version; they do not copy engineering data.
- Further associations (`PlcTerminalRef`, `PlcTargetRef`,
  `PlcAddressSchemeConfig`, `PlcDisplayTemplate`) follow the same pattern:
  stable identity and references instead of duplicated fields.

The project XML gets one new root child:

```xml
<project ...>
  ...
  <plc_manager version="1">
    <plc_station uuid="{...}" name="Station_1" comment="...">
      <plc_device uuid="{...}" kind="cpu" name="-K1"
                  manufacturer="Siemens" type="..." order_number="..."
                  address_owner_uuid="{...}" comment="...">
        <plc_module uuid="{...}" name="DI 16x24VDC" position="1"
                    manufacturer="Siemens" type="..." order_number="..."
                    comment="...">
          <plc_channel uuid="{...}" number="0" io_type="input"
                       signal_kind="digital" data_type="bool"
                       address="%I0.0" address_offset="0" address_length="1"
                       tag="Start_PB" function_text="..." comment="NO"/>
        </plc_module>
      </plc_device>
    </plc_station>
  </plc_manager>
</project>
```

Rules:

- `<plc_manager>` is written only when the new model is non-empty. A
  project without it keeps its XML unchanged.
- The block is registered with the project database as a known child so
  it is not duplicated as a foreign block.
- `version` identifies the schema version. Readers accept unknown
  attributes/elements as far as possible and do not write them back
  destroyed.
- All object references use UUIDs, never XML paths or vector indexes.
- Empty optional attributes are left out. Unknown XML is preserved on
  round-trip where the owning object is kept.
- Loading the model emits no change signals and does not mark the project
  dirty. Every user change goes through a `QUndoCommand` on the project
  undo stack.

## Consequences

- P1 implements the model, XML round-trip and database synchronization.
- The old PLC blocks and database views remain independent and are not
  read or written by this model (see ADR 0004).
- Placements can outlive model objects; such placements are marked
  orphaned and are reported instead of silently deleting data.
