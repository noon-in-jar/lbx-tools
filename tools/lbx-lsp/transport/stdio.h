#pragma once

#include <lsp/io/stream.h>

namespace lbx::lsp {

// Strict stdio transport for the external framework's existing framing.
class StdioStream final : public ::lsp::io::Stream {
public:
    StdioStream();
    void read(char* buffer, std::size_t size) override;
    void write(const char* buffer, std::size_t size) override;
};

} // namespace lbx::lsp
