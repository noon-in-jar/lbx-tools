# LBX language server

Configure an editor to launch `lbx-lsp` (at the build-directory root, or its
configuration subdirectory for multi-configuration generators) on standard input/output for `.lbx` and
`.lbxh` files. Standard output contains protocol frames; errors go to standard
error. `--help` prints usage to standard error. Default profile is Core;
`--profile core` or `--profile ladybyte` selects the syntax for the entire server
process.

Run `lbx-lsp --profile ladybyte` for Ladybyte markup. The server uses the
linked LBX compiler for diagnostics and semantic tokens. The pinned version
supports inline text, scoped `Style` blocks, forms, tables, disclosures,
overlays and responsive images. For example, it reports a misplaced `Summary`
inside `Details`. Inline CSS is highlighted as a string.

Both native and WebAssembly builds support full document synchronization,
UTF-16 positions, versioned diagnostics with related notes, and semantic
tokens for LBX markup.

## Optional C++ language features with clangd

The Node package includes clangd 23.1.5 compiled to WebAssembly by
[decomp.me](https://github.com/decompme/clangd-wasm-core). See
`bin/clangd/LLVM-LICENSE.txt` in the package for its license. A local
worker runs it with the same LBX source maps as the native server. It reads
requested project files into memory (up to 32 MiB per file) and keeps writes
in memory. Restart the server after changing on-disk dependencies or compiler
flags. The bundle does not supply a C++ SDK, standard library or system
headers. Provide include paths in the compilation database as needed.
Use `--no-clangd` to skip loading the worker.

For a native build, install clangd separately. The native LBX
server starts one clangd subprocess found on `PATH`. No second editor extension
or C++ parser in LBX is needed. It still provides native LBX syntax diagnostics
and markup tokens if clangd cannot be started. Use:

```text
lbx-lsp --profile core --clangd /absolute/path/to/clangd --compile-commands-dir /project/build
```

`--no-clangd` disables the backend. `LBX_CLANGD_PATH` and
`LBX_COMPILE_COMMANDS_DIR` environment variables are alternatives for editors
that cannot pass extra arguments (explicit CLI options win). An empty
`LBX_CLANGD_PATH` disables the backend. External executable paths work only
in native builds. Leave `LBX_CLANGD_PATH` unset for bundled clangd. Use a trusted executable and a trusted project configuration.

For accurate C++ includes, compiler definitions and standard, configure the
project with a CMake generator supporting `CMAKE_EXPORT_COMPILE_COMMANDS=ON`
(e.g. Ninja), and build its generated LBX headers. The server discovers the
compilation database in the workspace root, its `build/` directory, or one
unambiguous direct subdirectory of `build/`. A root copy made by CMake Tools is
accepted, using the original generated paths and CMake cache/compile working
directory rather than the copy location. Use the option above to select among
multiple configurations. The Output panel shows the selected database and each
C++ projection URI; check these if an included LBX header is parsed as raw markup. With standard `lbx_add_sources` layout
it matches the original path to the exact generated `.lbx.cc` compilation
entry or a generated `.lbxh` header under `lbx/<target>/<signature>/`, preserving
clangd's actual compile command and includes. If no unambiguous entry matches,
clangd gets a virtual sibling C++ document (`.lbx.cc` or `.lbxh.hpp`) and uses its
normal fallback/inferred compile command with C++23 fallback flags. There may
be include/macro diagnostics until a correctly configured database and generated
headers are available. No original, generated or build file is overwritten.

The existing compiler generates a C++ projection of each current valid LBX
snapshot without line directives, plus the byte source map. Clangd analyses
that unsaved overlay. The server converts both sides via the compiler's UTF-16
position API and maps version-matched C++ diagnostics, semantic tokens, hover,
completion, go-to-definition and references back to the original document. LBX
markup tokens take precedence over overlapping clangd tokens. Completion edits
must be wholly in an exact native C++ span; arbitrary backend commands and
unmappable edits are dropped. Generated-only diagnostics/locations are omitted.

## Limitations

- If LBX markup is incomplete or invalid, its parser still supplies markup
  diagnostics/recovery tokens but native C++ analysis is temporarily suspended;
  it resumes when markup becomes valid. Invalid UTF-8 is reported at a
  zero-width valid-prefix boundary. Older/equal version changes and ranged edits
  are ignored. The line model handles LF/CRLF, not standalone CR.
- C++ semantic coloring is limited to clangd's semantic token coverage, not a
  full lexical C++ grammar. We do not synthesize C++ keywords or string tokens.
- Navigation into ordinary C++ files is forwarded. Generated LBX locations are
  mapped only when their original document is open with a current projection;
  closed/generated LBX destinations are suppressed rather than guessed. Build
  generated headers before opening sources, and save/build changed included
  headers for authoritative cross-file analysis. Unsaved overlay effects across
  different translation units depend on clangd.
- One selected compile context per workspace/process; multiple ambiguous target
  entries suspend native C++ analysis rather than silently choose one. Custom generated layouts,
  nested workspace roots, network/UNC file URIs and unusual toolchains may need an explicit database.
  The server does not run build/configure commands, query external compiler
  drivers, or enable clangd background indexing. Native request waits are bounded
  (2.5 seconds; initialization 5 seconds) and return empty on timeout.
- No rename, code actions, formatter, linter, folding, incremental sync, custom
  C++ parser, or editor packaging in this repository yet.

## Test

WASM builds with bundled clangd run both profile tests automatically. To exercise a real native
server and clangd over stdio in both parser profiles, configure also with
`-DLBX_TOOLS_TEST_CLANGD=/absolute/path/to/clangd` and run `ctest --output-on-failure`.
