# Independent engine design

No TexGen/DynDOLOD executable, source, code or output is invoked. All generation algorithms are original implementations.

## Format implementation layers

- `BinaryReader`: bounded little-endian primitives.
- `NifHeaderReader`: Bethesda NIF header incl. stream header, string table and groups; not a full NIF parser yet.
- `DdsHeaderReader`: DDS header inspection; not a pixel decoder/encoder yet.

## Planned format milestones

1. NIF: version-aware header, block table, strings, block payloads, graph model, geometry blocks, skinning, shader properties, writer and round-trip tests.
2. DDS: legacy and DX10 headers, BC1/2/3/4/5/6H/7 decoding, uncompressed formats, mip chains, texture writer.
3. Plugin files: TES4 header, GRUP/record framing, FormID resolution, worldspace/cell/reference records, safe writer preserving unknown subrecords.
4. Archives: BSA and BA2 directory tables, compression and asset extraction/virtual file system.
5. Generation: atlas packing, billboard renderer, terrain quadtree, object LOD selection, tree LOD, plugin output and validation.

## Safety and correctness

Every parser must:
- Validate lengths, offsets, counts and compression bounds.
- Preserve unknown records/blocks whenever possible.
- Have malformed-input tests and round-trip fixtures.
- Write to a staging directory and never modify source mods.
- Validate output before presenting it as installable.

A parser that only recognizes a header is not advertised as full format support.
