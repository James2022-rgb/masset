# masset

Minimal asset-loading library. Exposes `masset::IAssetManager`, a
process-global singleton that resolves asset paths and loads file
bytes, with per-platform backends:

- Windows / Linux: assets resolve as `<cwd>/assets/<asset_path>`.
  The current working directory MUST contain the `assets/`
  directory.
- Android: assets load from the APK via `AAssetManager` (the APK
  packs them under `assets/assets/`; the outer level is the APK
  assets root implicit to `AAssetManager_open`).

Consumers use it for shader sources (`.slang`), fonts, and other
runtime data files.

## Language

All code comments MUST be written in English.

## Symbols

It is forbidden to use the full width forms of symbols that have
counterparts in ASCII. e.g. `()`, `:`, `,`, `0-9`.

## Coding style

- `m<short>` library naming.
- `src/<libname>/{public,private}` layout; public include path is
  reached as `#include "masset/public/masset.h"`.
- TU header first in each `.cpp`, then C++ system headers, then
  external headers, then public project headers, then private
  project headers -- each group separated by a blank line.

## Build

CMake-based C++23 static library. Typically consumed as a
sibling-lib `add_subdirectory(... masset ...)` from a parent
project's `CMakeLists.txt`. The parent provides the `mbase` target
(linked PUBLIC); masset does not pull it in itself.

Target name: `masset`.

## Public API

- `IAssetManager::Get()` -- process-global instance.
- `LoadAsset(asset_path) -> optional<vector<byte>>` -- whole-file
  read.
- `LoadAssetEx(asset_path, out_bytes, out_last_modified_time)` --
  read + timestamp in one call (drives shader-cache invalidation
  in consumers).
- `GetAssetLastModifiedTime(asset_path, out_time)` -- Windows /
  Linux: filesystem mtime; Android: APK last-update time.

The public types live in namespace `masset`.

## Dependencies

- `mbase` -- logging / assertions. Linked PUBLIC; provided by the
  parent.

## Commit messages

Conventional-Commits-style with the lib as the scope, e.g.
`feat(masset): ...`, `fix(masset): ...`, `docs(masset): ...`.
