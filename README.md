# LBX Tools

Native developer tooling for [LBX](https://github.com/noon-in-jar/lbx). This
repository contains the protocol-independent `lbx::tooling` library and the
editor-independent `lbx-lsp` language server. The compiler remains in LBX;
Ladybyte UI/runtime implementation remains in Ladybyte. No editor extension or
runtime framework is required to build the tools.

## Build and test

CMake 4.0+, C++23, Git (for fetching pinned sources), and Python 3 (LSP integration
tests only) are required. With Ninja installed:

```sh
cmake --preset dev
cmake --build --preset dev --parallel 2
ctest --preset dev
```

To build just the reusable tooling library without downloading or building the
LSP framework, use the `tooling-only` preset or `-DLBX_TOOLS_BUILD_LSP=OFF`.
See [building](docs/building.md) for non-preset commands, dependency overrides,
installation and test options.

## Use the language server

Configure an editor's LSP client to launch `lbx-lsp` over stdio for `.lbx` and
`.lbxh`. Default syntax is Core; use `--profile ladybyte` for Ladybyte syntax.
Install optional `clangd` on `PATH` for native C++ diagnostics, semantic tokens,
completion, hover and navigation inside LBX files. See [language server](docs/tools/lbx-lsp.md) for setup, capabilities and limitations.

## Project layout

- `libs/tooling` — compiler-backed analysis, source mapping and document snapshots.
- `tools/lbx-lsp` — native LSP adapter and executable.
- `cmake` — pinned dependency selection; `tests` — local unit and integration tests.
- `docs` — [architecture](docs/architecture.md), building and tool documentation.

Formatter, linter, documentation generation, inspection and automatic fixes are
future tools, not implemented today. See [development guidelines](DEVELOPMENT.md).

LBX Tools is MIT licensed; third-party licenses and attribution are in `licenses/`.
