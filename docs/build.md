# Building wimd

Use an **x64 Developer PowerShell for Visual Studio** with Desktop development
with C++, the Windows SDK, CMake 3.24 or newer and Ninja. The default build
also needs stable Rust (MSVC target) and Cargo for the optional Mermaid helper.

## Build and test

Use separate presets for development and release builds. Each has its own
CMake cache, Cargo target directory, test executable and portable output.

| Preset | C++ configuration | Build tree | Portable reader |
| --- | --- | --- | --- |
| local | RelWithDebInfo | `build/local` | `out/local/wimd-dev.exe` |
| release | Release | `build/release` | `out/release/v<version>/wimd-<version>.exe` |

Run these commands from the repository root, stopping if any step fails:

```powershell
$preset = 'local'  # or 'release'
cmake --preset $preset
cmake --build --preset $preset
ctest --preset $preset
cmake --install "build/$preset"
```

The last step stages the reader, its matching helper and the MD4C license
under `out/<preset>`. Neither preset changes file associations or updates
the installed copy.

## Install or update the release

The project version in `CMakeLists.txt` controls the release directory,
executable name and Windows file metadata. Bump it before publishing a new
build. Keep the helper beside the versioned executable.

After staging a tested release, close the installed reader. From the
repository root, archive and activate it for the current user:

```powershell
.\scripts\Use-Release.ps1 -Version 0.1.0 -Install
```

The script keeps each matching reader, helper and license together under
`%LOCALAPPDATA%\Programs\wimd\releases\v<version>`. It refuses to replace an
existing archive with different files. To list installed versions and
switch back to one without rebuilding, omit `-Install`:

```powershell
Get-ChildItem "$env:LOCALAPPDATA\Programs\wimd\releases" -Directory
.\scripts\Use-Release.ps1 -Version 0.1.0
(Get-Item "$env:LOCALAPPDATA\Programs\wimd\wimd.exe").VersionInfo.ProductVersion
```

For double-clicks in Explorer, choose
`%LOCALAPPDATA%\Programs\wimd\wimd.exe` as the default for `.md` files.
Do not register an executable under `build` or `out`. This keeps the
association stable when the checkout is moved, rebuilt or removed.

## Reader only

No Rust toolchain is required. Use separate build and output folders so an
existing helper is not picked up during the fallback test.

```powershell
cmake -S . -B build/core -G Ninja -DCMAKE_BUILD_TYPE=Release -DWIMD_MERMAID=OFF
cmake --build build/core
ctest --test-dir build/core --output-on-failure
cmake --install build/core --prefix out/core
```

## Dependencies and tests

CMake fetches a SHA-256-pinned MD4C source archive. For an offline build set
`-DFETCHCONTENT_SOURCE_DIR_MD4C=<absolute path to the extracted MD4C source>`.
For Mermaid, first cache the locked crates with
`cargo fetch --locked --manifest-path tools/mermaid/Cargo.toml`.

CTest launches a separate test executable with a hidden RichEdit window. It
checks the [sample](../examples/中文%20sample.md), including its Unicode path,
read-only state, native table, escaped text, adjacent diagrams or fallback
source, search, link clicks, and history. The test uses the original checkout
so the sample's relative link can open the repository README.
Set `-DBUILD_TESTING=OFF` to omit the test executable.
