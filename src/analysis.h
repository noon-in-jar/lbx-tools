#pragma once

#include <lbx/profile.h>
#include <lsp/types.h>
#include <string>
#include <vector>

namespace lbx_tools {

struct Analysis {
    std::vector<lsp::Diagnostic> diagnostics;
    std::vector<lsp::Uint> semanticTokens;
};

// The indices in this legend are part of the server's advertised protocol.
std::vector<std::string> semanticTokenTypes();

// All ranges and tokens refer to the same immutable source snapshot.
Analysis analyze(const lsp::DocumentUri& uri, const std::string& text, lbx::Profile profile);

} // namespace lbx_tools
