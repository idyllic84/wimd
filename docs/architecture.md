# Architecture

wimd treats Markdown as a document, not a web page. Reading, selection,
copying and navigation are the primary interactions. Editing is deferred;
the rendered RTF is a display format, not a source for writing Markdown.

| Directory | Role |
| --- | --- |
| `src/app/` | Win32 window, menus, RichEdit hosting, search and navigation |
| `src/render/` | MD4C callbacks, RTF generation, table sizing and diagram IPC |
| `tools/mermaid/` | Optional Rust process that converts one diagram to PNG |
| `tests/` | Integration checks against the native control |
| `examples/` | A document for manual reading and regression tests |

## Rendering

MD4C parses UTF-8 input. The renderer emits escaped RTF and records headings
and link destinations separately. RichEdit fields carry generated IDs rather
than raw destinations. Tables and shaded blocks use native RTF cells. On
resize, wimd updates cached column boundaries and image dimensions instead
of parsing the file or re-rendering diagrams.

## Diagrams

The reader starts the helper from its own directory without a console and
exchanges source and PNG bytes through anonymous pipes. Windows Imaging
Component decodes the PNG and a memory-backed metafile embeds it in RichEdit.
The helper does not resolve external SVG image references.

Rendering is synchronous. Each document has a budget of 24 attempts and
12 seconds. Each diagram has a 32 KiB input limit and a five-second timeout.
When rendering is unavailable or fails, the code remains readable.
