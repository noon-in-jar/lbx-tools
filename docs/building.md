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

- LBX: `aef3184e630ba456b8d36e1db3acbe5cec6c2d97c9aed37678b09c6e5d1f2d40`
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
