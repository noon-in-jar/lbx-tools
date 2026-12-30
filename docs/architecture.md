# Architecture

```text
lbx-lsp -> lbx-lsp-core -> lbx::tooling -> lbx::compiler
                  |                         (LBX repository)
                  +-> lsp-framework + Threads
```

The `libs/tooling` headers and static archive contain no LSP, JSON, editor, or
Ladybyte framework types. `Analysis` owns the compiler's recovered `ParseResult`,
lossless `Token`s and `SourceFile`. Its `completeSource` flag distinguishes a
complete UTF-8 map from the valid prefix before malformed bytes. No parser,
lexer, AST or source position machinery is duplicated. Tokenization failure in
recovery may leave an empty stream. `DocumentSnapshot` always retains the raw
text (including invalid bytes), version, selected profile and owned analysis.
`Document::replace` rejects non-increasing versions and constructs the new
snapshot completely before assignment. References to its old snapshot are valid
only until a successful replacement. These source-level interfaces are internal
development APIs, not a stability promise.

The LSP adapter uses the external framework's typed dispatch/framing; namespace
`lbx::lsp` is distinct from `::lsp`. `main.cc` handles options, transport and
errors. `server.cc` registers lifecycle handlers; `documents.cc` owns the
framework URI map and synchronization, and publishes diagnostics. The
`protocol` converters translate compiler byte ranges to UTF-16 LSP ranges using
`SourceFile`; `features/semantic_tokens.cc` owns the unchanged legend and delta
encoding. `transport/stdio.cc` provides strict binary stdio on Windows and
rejects truncated reads. LBX document operations remain synchronous; the optional clangd reader publishes versioned C++ diagnostics asynchronously. URI paths are identifiers in the LBX document library; only the optional
clangd adapter uses workspace file paths to select compile commands. Semantic tokens are encoded
from the cached compiler stream on request; no additional parsing occurs.

The top-level CMake orchestrates components; only an enabled LSP component
loads the framework. Target-local C++23, explicit static libraries and scoped
framework options keep the dependency direction and build surface narrow.

New native tools should be dependents of `lbx::tooling` only when genuinely
reusing its services; place each in its own tool directory and add focused tests
and documented behavior. Add shared APIs based on concrete callers rather than
placeholder abstractions. Keep the compiler authoritative, editor integrations
and Tree-sitter outside this repository, and do not add workflows or release
automation during local development.

## Optional C++ language backend

`tools/lbx-lsp/clangd` owns the native editor-independent clangd bridge using
`lsp-framework` process and JSON-RPC facilities. It has no C++ parser or editor
API. `Projection` owns an original/generated pair and compiler source map;
`Paths` selects the real CMake-generated URI from a compilation database without
writing files. The backend reader maps diagnostics under a snapshot lock; only
matching backend revisions can publish against current editor versions. Requests
use unsaved projected text and discard locations/edits without an exact source
mapping. The LBX compiler, shared tooling library, and markup token pipeline
remain usable without the backend. See [language server](tools/lbx-lsp.md) for
usage, current build-layout rules, and limitations.

The Node build reuses the C++ backend's projection, request mapping and
diagnostic handling. `wasm/bridge.cjs` waits for input and RPC replies using
a message port and an atomic wakeup. An I/O worker owns asynchronous stdin
reads and supervises the clangd worker, so editor input continues if clangd
fails to load. The clangd worker adapts the packaged Emscripten runtime to
Node and loads requested files into its in-memory filesystem.
