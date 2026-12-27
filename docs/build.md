# Building wimd

Use an **x64 Developer PowerShell for Visual Studio** with Desktop development
with C++, the Windows SDK, CMake 3.24 or newer and Ninja. The default build
also needs stable Rust (MSVC target) and Cargo for the optional Mermaid helper.

## Build and test

From the repository root:

```powershell
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
cmake --install build/release --prefix out
```

The last step copies the reader, helper and MD4C notice into `out`. It does
not require administrator rights or change the registry. Only the reader and
helper are executable components; do not use the helper as a file association.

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
