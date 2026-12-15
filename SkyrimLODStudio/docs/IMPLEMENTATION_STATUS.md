# Implementation status - v0.11

## Implemented and covered by tests
- NIF header (including Bethesda stream header, export strings, string table, groups) and block-directory reader.
  Structural only: block payloads are preserved but not interpreted.
- BSVertexDesc decoding using the real VertexFlags bit layout (incl. UV2, skinning = 12 bytes) and bounded
  vertex-stream decoding (float3 position, half-float UV; other channels exposed as byte ranges).
- DDS header inspection; BC1/BC3 first-mip decoding (legacy FourCC and DX10 headers, typeless/UNORM/sRGB).
- Deterministic rectangle atlas packing.
- Mesh validation, spatial clustering reducer, LOD chain helper.
- BSA v104 (zlib) / v105 (LZ4 frame) archive reader, with in-house zlib-inflate and LZ4 decoders checked against
  real zlib output and hand-assembled LZ4 blocks. LZ4 checksums are not verified.
- Virtual file system (loose files beat archives, later mounts win), archive load-order helper, Plugins.txt parser.
  Limitation: plugin order is taken as listed; master/ESL sorting rules are not applied yet.
- File inspector (NIF/DDS/BSA) and read-only Data folder survey.

## Not implemented (required before real LOD generation)
1. Semantic NIF parsing (NiNode transforms, BSTriShape/BSLightingShaderProperty, etc.) and a NIF writer.
2. Wiring the VFS into the UI, reading Plugins.txt/skyrim.ini automatically, and BSA v103 / BA2 support.
3. ESP/ESM/ESL parsing (worldspaces, cells, REFR/STAT records) and a plugin writer.
4. DDS encoding (BC1/BC3/BC7), mip generation, atlas image emission and UV remapping.
5. Terrain LOD (heightmap quadtree, BTR/BTO output), object LOD, tree LOD and billboards.
6. Output validation and mod-manager packaging.

Each item is a substantial project on its own; none is faked in the UI.

## Verification status
- Engine library and all 9 test suites compile and pass with g++ (C++20) on Linux.
- The Qt GUI has been written but not yet compiled in the environment used for this revision (no Qt available);
  the first CI/local Windows build is the first compile of the GUI sources.
