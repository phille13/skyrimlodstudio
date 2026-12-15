# Skyrim LOD Studio  (v0.11)

A native C++20 / Qt 6 desktop application working toward an independent TexGen + DynDOLOD replacement.

## What works today

| Area | State |
| --- | --- |
| Game folder detection and validation (Steam / GOG / registry) | Working |
| Data folder survey: plugins, BSA archives, loose meshes and textures | Working |
| **File inspector**: NIF header, stream version, block directory, string table; DDS info with BC1/BC3 preview; BSA contents | Working |
| BSA archive reader (v104/v105), virtual file system, load-order helpers | Engine done, tested; not yet used by the UI |
| NIF structural reader (modern Skyrim layout, payloads preserved byte-for-byte) | Working, tested |
| Bethesda vertex descriptor + vertex stream decoding | Working, tested |
| DDS BC1/BC3 decoding | Working, tested |
| Atlas rectangle packer, mesh validation and clustering reducer | Engine code, tested |
| **LOD generation** (terrain, object, tree, billboards, plugin output) | **Not implemented** |

The Generate button is intentionally disabled so the app can never write invalid LOD files into a load order.
See `docs/IMPLEMENTATION_STATUS.md` for the detailed gap list.

## Getting the Windows exe

**Option A - GitHub Actions (no local setup).** Push this folder to a GitHub repo. The *Build Windows exe*
workflow builds, runs the tests, and uploads `SkyrimLODStudio-win64.zip` as an artifact (and attaches it to a
release when you push a tag such as `v0.11.0`). Unzip and run `SkyrimLODStudio.exe`.

**Option B - local build.** Requirements: Windows 10/11, Visual Studio 2022 (Desktop development with C++),
CMake 3.24+, Qt 6.5+ (MSVC 64-bit kit). From a *Developer PowerShell for VS 2022*:

```powershell
.\build_windows.ps1 -QtDir "C:\Qt\6.7.3\msvc2019_64"
```

This builds, runs the tests, and produces `dist\SkyrimLODStudio.exe` (with the Qt runtime beside it) plus
`SkyrimLODStudio-win64.zip`.

Engine-only build/tests on any platform (no Qt needed):

```
cmake -S . -B build -DBUILD_GUI=OFF && cmake --build build && ctest --test-dir build
```

## Licensing

Original source code. Qt is a separate dependency under its own license (distributing the exe with the Qt DLLs
means complying with LGPL: keep the DLLs dynamic and include the Qt license notice). No DynDOLOD/TexGen code or
assets are included, and none of those tools are invoked. Third-party format libraries (for example nifly, which is
GPL-3.0) may only be added after a license review.
