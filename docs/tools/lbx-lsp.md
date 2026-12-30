# LBX language server

Configure an editor to launch `lbx-lsp` (at the build-directory root, or its
configuration subdirectory for multi-configuration generators) on standard input/output for `.lbx` and
`.lbxh` files. Standard output contains protocol frames; errors go to standard
error. `--help` prints usage to standard error. Default profile is Core;
`--profile core` or `--profile ladybyte` selects the syntax for the entire server
process. No native compiler subprocess or filesystem scanning is needed.

Run `lbx-lsp --profile ladybyte` for Ladybyte markup. The server uses the
linked LBX compiler for diagnostics and semantic tokens. The pinned version
supports inline text, scoped `Style` blocks, forms, tables, disclosures,
overlays and responsive images. For example, it reports a misplaced `Summary`
inside `Details`. Inline CSS is highlighted as a string.

Implemented: initialization, UTF-16 positions, full open/change/close text
synchronization, versioned snapshots, push syntax diagnostics with severity,
code and related notes, diagnostic clearing on correction and close, full
semantic tokens, and normal shutdown/exit. Older/equal version changes and
ranged edits are ignored. Invalid UTF-8 is reported at a zero-width valid-prefix
boundary, and incomplete markup can have missing tokens. Native opaque C++,
preprocessor directives, whitespace and recovery regions are not highlighted.

The server does not resolve C++ types, includes, symbols or macro-expanded code.
Its line model handles LF/CRLF, not standalone CR. No incremental synchronization,
completion, hover, navigation, formatting, linting, workspace indexing, rename,
code actions, folding or editor packaging exists yet.
