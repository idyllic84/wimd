# Third-party dependencies

wimd uses the RichEdit and imaging components supplied by Windows.

| Component | Purpose | License |
| --- | --- | --- |
| [MD4C 0.5.3](https://github.com/mity/md4c/tree/release-0.5.3) | Markdown parser and entity lookup | [MIT](https://github.com/mity/md4c/blob/release-0.5.3/LICENSE.md) |
| [mermaid-rs-renderer 0.3.1](https://crates.io/crates/mermaid-rs-renderer/0.3.1) | Mermaid to SVG | MIT |
| [resvg 0.47](https://crates.io/crates/resvg/0.47.0) | SVG rasterization and PNG output | Apache-2.0 or MIT |

The reader build downloads MD4C and installs its original license notice.
The optional Rust helper uses the versions pinned in
[Cargo.lock](../tools/mermaid/Cargo.lock). Review the full dependency tree
and include all applicable notices before distributing binaries:

```powershell
cargo tree --locked --manifest-path tools/mermaid/Cargo.toml
cargo metadata --locked --format-version 1 --manifest-path tools/mermaid/Cargo.toml
```

These licenses cover third-party components, not wimd's own source.
