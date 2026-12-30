# Building

Use CMake 4.0+, a C++23 compiler, Git, and Ninja for the presets. Python 3 is
only required when LSP integration tests are enabled. A normal CMake generator
also works, subject to the toolchain's upstream dependencies.

```sh
cmake -S . -B build/local
cmake --build build/local --parallel 2
ctest --test-dir build/local --output-on-failure
cmake --install build/local --prefix /path/to/install
```

`dev`, `release` and `tooling-only` configure/build/test presets are available.
Explicit targets are `lbx-tooling` (alias `lbx::tooling`), `lbx-lsp-core` (internal),
`lbx-lsp`, `lbx-tooling-tests` and `lbx-lsp-tests` (when enabled). The old test
executable/target `lbx-lsp-analysis-tests` has been replaced by the two component
unit-test targets. The executable name and command line are unchanged.

| Option | Default | Meaning |
| --- | --- | --- |
| `LBX_TOOLS_BUILD_LSP` | ON | Build LSP; OFF skips the framework entirely. |
| `BUILD_TESTING` | ON | Build local unit tests. |
| `LBX_TOOLS_BUILD_LSP_INTEGRATION_TESTS` | ON | Enable Python stdio tests if LSP/testing are enabled. |
| `LBX_SOURCE_DIR` | empty | Local LBX source checkout; takes precedence over installed selection. |
| `LBX_USE_INSTALLED` | OFF | Use an installed compatible static LBX 0.1 package; set `CMAKE_PREFIX_PATH`. |
| `LSP_FRAMEWORK_SOURCE_DIR` | empty | Local LSP framework source checkout. |

Default source revisions remain pinned:

- LBX: `4c64ff2c229723eecfdd07295b647d7fae1fdf49fd5af08be72e223433b2597a`
- lsp-framework: `a4389dda08c8151446826b3c23e38f7e7d1407cc`

For an offline source build, supply `-DLBX_SOURCE_DIR=/path/to/lbx` and, when
enabled, `-DLSP_FRAMEWORK_SOURCE_DIR=/path/to/lsp-framework`. Both are development
overrides; use compatible pinned revisions for reproducibility.

Tooling-only build:

```sh
cmake -S . -B build/tooling -DLBX_TOOLS_BUILD_LSP=OFF
cmake --build build/tooling --parallel 2
ctest --test-dir build/tooling --output-on-failure
```

Installation follows GNUInstallDirs: static `lbx-tooling` archive and headers,
`lbx-lsp` when enabled, and relevant licenses. Dependency installs are excluded.
The shared library exposes a source-build CMake target; an installed archive
consumer must separately supply the matching compiler headers/library. No stable
ABI or installed CMake package export is promised in this early milestone.

## WebAssembly server for VS Code

Use Emscripten (tested with 7.0.5), Node.js, Ninja and Python 3. Run these
commands from the LBX Tools root with the Emscripten environment active.

```sh
npm ci
npm run build:wasm
ctest --test-dir build/wasm --output-on-failure
cmake --install build/wasm --prefix "$PWD/build/wasm/package"
node build/wasm/package/bin/lbx-lsp.cjs --help
```

Keep `bin/lbx-lsp.cjs`, `bin/lbx-lsp.wasm` and `bin/clangd/` together.
The build copies the pinned `@decompme/clangd-wasm-core-small` runtime and
LLVM license from npm. End users need no separate download. For a smaller
standalone LBX-only build, configure a separate build directory with
`emcmake cmake -S . -B build/wasm-lite -G Ninja -DLBX_WASM_CLANGD=OFF`.
The launcher runs the same stdio server and accepts the same profile arguments as the native build.
It requires a Node extension host with WebAssembly exception support. Browser
workers and vscode.dev are outside this build's scope.

Run `npm pack` at the repository root to build and test the server and
create a tarball containing the Node launcher, WASM and license notices.
Inspect the tarball before publishing it with `npm publish ./<tarball>.tgz`.
The extension pins the published package and stages the server from its
installed dependencies.

```sh
cd ../lbx-vscode
npm ci
npm run package:wasm
npm run test:integration -- --vsix dist/vscode-lbx-wasm.vsix
```
