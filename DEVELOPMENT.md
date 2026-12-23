# Development

Keep the compiler and specification in LBX, developer tooling here, and UI and
rendering in Ladybyte. Review the [architecture](docs/architecture.md) and
[building guide](docs/building.md) before introducing components. Use C++23,
`.cc`, RAII and owned compiler types. Keep tooling headers free of protocol or
editor dependencies. Capability changes must be backed by real behavior.

Run local CTest in both full and tooling-only configurations. Unit tests cover
compiler analysis, documents, positions and LSP conversion; Python integration
tests use the actual executable for stdio framing, lifecycle and document flows.
Inline test sources intentionally preserve precise UTF-8/CRLF bytes without
separate fixtures. Record actual test commands and untested environments in the
implementation report; do not claim cross-platform verification prematurely.
Avoid CI, packaging/release automation and speculative future scaffolding.
