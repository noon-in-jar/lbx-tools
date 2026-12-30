#include "stdio.h"
#ifdef LBX_WASM_CLANGD
#include "wasm/bridge.h"
#endif
#include <cstdio>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace lbx::lsp {

StdioStream::StdioStream() {
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) < 0 || _setmode(_fileno(stdout), _O_BINARY) < 0)
        throw ::lsp::io::Error("cannot set binary standard IO mode");
#endif
}

void StdioStream::read(char* buffer, std::size_t size) {
#ifdef LBX_WASM_CLANGD
    wasm::read(buffer, size);
#else
    if (size && std::fread(buffer, 1, size, stdin) != size)
        throw ::lsp::io::Error("standard input closed or truncated");
#endif
}

void StdioStream::write(const char* buffer, std::size_t size) {
    if ((size && std::fwrite(buffer, 1, size, stdout) != size) || std::fflush(stdout) != 0)
        throw ::lsp::io::Error("standard output write failed");
}

} // namespace lbx::lsp
