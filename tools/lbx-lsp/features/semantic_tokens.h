#pragma once
#include <lbx/tooling/analysis.h>
#include <lsp/types.h>
#include <string>
#include <vector>

namespace lbx::lsp {

std::vector<std::string> semanticTokenTypes();
std::vector<::lsp::Uint> encodeSemanticTokens(const tooling::Analysis&);

} // namespace lbx::lsp
