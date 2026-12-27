# wimd

A small, read-only Markdown viewer for Windows. Open a file from Explorer,
read it, copy text and follow links. No browser engine, JavaScript or local server.

![wimd rendering a Markdown document with a table and a Mermaid flowchart](docs/preview.png)

## Getting started

[Build wimd](docs/build.md) with the Windows C++ toolchain. The viewer runs
as a single `wimd.exe`. Keep `wimd-mermaid.exe` beside it if you want diagrams.

```powershell
.\out\release\v0.1.0\wimd-0.1.0.exe ".\examples\中文 sample.md"
```

For Explorer, [install or roll back a release](docs/build.md#install-or-update-the-release)
in a permanent folder. Right-click a `.md` file, select **Open with → Choose
another app**, browse to the installed **wimd.exe**, and choose **Always**.
The application does not change file associations itself. Local development
builds use a separate executable, `out/local/wimd-dev.exe`.

## Reading

wimd uses the Windows RichEdit control for text selection, copying and layout.
It renders headings, lists, task markers, block quotes, tables with aligned
columns, inline code and shaded code blocks. The current menus are in Chinese.

| Action | Shortcut |
| --- | --- |
| Open a file | Ctrl+O |
| Select all / copy selected text | Ctrl+A / Ctrl+C |
| Find text | Ctrl+F |
| Next / previous match | F3 / Shift+F3 |
| Back / forward | Alt+Left / Alt+Right |
| Narrow / standard / wide / full window | Ctrl+1 / Ctrl+2 / Ctrl+3 / Ctrl+4 |
| Toggle dark background | Ctrl+D |
| Reload near the current position | F5 |
| Close | Ctrl+W |

Use the buttons above the document or **视图** (View) to change the reading
column or switch between light and dark backgrounds. The current width is
highlighted. **阅读** (Read) includes search, history, select all and copy. Narrow, standard and wide cap the column at 640, 864
and 1152 logical pixels. Full width is the default and keeps only the page margins. The reader
remembers both preferences for your Windows account. Tables, code and
diagrams follow the column width; changing themes also redraws Mermaid.

Click a heading link such as [Mermaid](#mermaid) or open a [relative Markdown file](docs/build.md).
HTTP and HTTPS links require confirmation before opening in the default browser.

## Inline symbols

In ordinary text, single LaTeX symbols such as `$\rightarrow$`, `$\alpha$`
and `$\infty$` display as selectable Unicode text (→, α, ∞). Commands are
case-sensitive. Code spans and code blocks keep their original text.
See the [supported symbols](src/render/math_symbols.h).

## Mermaid

The optional native helper renders fenced Mermaid blocks locally. It uses a
Rust renderer, not Mermaid.js, so layouts and syntax support can differ.
If the helper is absent or a diagram fails to render, wimd shows its source.

```mermaid
flowchart LR
    A[Markdown] --> B[MD4C]
    B --> C[RTF]
    C --> D[RichEdit]
```

## Scope

- Windows 10/11 x64. UTF-8 documents up to 16 MiB, with or without a BOM.
- No editing, scripts, HTML rendering or remote image requests.
- Ordinary Markdown images display their alt text. Full math typesetting and code syntax
  highlighting are not implemented.

See [build and test instructions](docs/build.md), [architecture](docs/architecture.md)
and [third-party dependencies](docs/dependencies.md).
