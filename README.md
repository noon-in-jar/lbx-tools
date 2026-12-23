# LBX Tools

Native developer tooling for [LBX](https://github.com/noon-in-jar/lbx),
starting with an editor-independent language server. The first implementation
(LBX-001) is C++23 and communicates using Language Server Protocol over stdio.
It statically links the existing LBX compiler frontend rather than implementing
another lexer or parser.

## Build and test

Requirements: CMake 4.0+, a C++23 compiler, Git (for fetching sources), and Python
3 for tests. The default configuration fetches pinned source revisions:

| Dependency | Pinned Git revision |
| --- | --- |
| [LBX compiler](https://github.com/noon-in-jar/lbx) | `aef3184e630ba456b8d36e1db3acbe5cec6c2d97c9aed37678b09c6e5d1f2d40` |
| [lsp-framework](https://github.com/leon-bckl/lsp-framework) | `a4389dda08c8151446826b3c23e38f7e7d1407cc` |

```sh
cmake -S . -B build
cmake --build build --parallel 2 --target lbx-lsp lbx-lsp-analysis-tests
ctest --test-dir build --output-on-failure
```

If using existing source checkouts, configure with
`-DLBX_SOURCE_DIR=/path/to/lbx -DLSP_FRAMEWORK_SOURCE_DIR=/path/to/lsp-framework`.
Alternatively, use an installed compatible static LBX 0.1 package with
`-DLBX_USE_INSTALLED=ON -DCMAKE_PREFIX_PATH=/path/to/install`. The overrides
are intended for development; the pinned revisions above define the tested
baseline. Set `-DBUILD_TESTING=OFF` to omit the tests and Python requirement.
For installation, build all targets then run `cmake --install build --prefix /path/to/install`.

## Start from an editor

Configure the editor's LSP client to launch the built `lbx-lsp` executable with
stdio transport and register LBX source/header files (`.lbx`, `.lbxh`). On
multiconfiguration generators the binary is in the corresponding configuration
subdirectory. The default compiler profile is `core`; run the same server with
`--profile ladybyte` for a Ladybyte project. This setting applies to all open
buffers for that server process. No additional compiler binary or network
service is required. Standard output contains only protocol frames; errors go
to standard error. `--help` prints usage to standard error.

## Implemented capabilities

- LSP initialization and graceful shutdown/exit with UTF-16 positions.
- Full-text open/change/close synchronization; each open URI has a versioned
  in-memory snapshot. Older/equal version changes are ignored. Ranged changes
  are not accepted because full synchronization is advertised.
- Push syntax diagnostics from `lbx::parseTolerant`, including severity, code,
  message and same-document related notes. A correction or close clears stale
  diagnostics. Invalid UTF-8 produces a zero-width location at the first invalid
  byte's valid-prefix boundary, not a fictional UTF-16 column.
- Full semantic tokens from the compiler's lossless token stream, split at line
  breaks and delta encoded in UTF-16. The legend uses standard token types for
  markup; native opaque C++, preprocessor directives, whitespace and recovery
  regions are not analyzed or highlighted. An incomplete recovery tree may
  provide fewer tokens than a complete document, or an empty result.

Document operations run synchronously in message order to avoid stale results.
The server uses editor-provided text, not file reads; URI paths are only
identifiers. Syntax checking does not resolve C++ types, includes, symbols or
macro-expanded code. No incremental synchronization, formatting, linting,
completion, navigation, Tree-sitter or editor packaging is included in this
milestone. No workspace-wide scanning is performed. The compiler's line model
handles LF and CRLF; standalone CR is not treated as a line break.

## Licenses

LBX Tools is MIT licensed. The pinned LBX compiler and lsp-framework licenses
and the latter's LSP metamodel attribution are in `licenses/` and are installed
alongside the executable. The metamodel originates with Microsoft, is CC BY 4.0,
and is consumed unchanged through lsp-framework's generator.

## Verification

The initial implementation was built and tested locally on Linux x86_64 using
GCC 14.2, CMake 4.1.2 and Ninja, with both pinned source checkouts supplied to the
configuration. The default FetchContent configuration was also verified to
fetch both exact pins. The CTest analysis and stdio tests exercise diagnostic
ranges and related notes, Unicode/CRLF positions, invalid UTF-8 recovery,
full-document changes, profile selection, semantic-token encoding, malformed
messages, unsupported requests, and normal/abnormal shutdown. Windows, macOS,
other architectures, and installed-package builds have not been tested.
