#pragma once
#include <lbx/tooling/analysis.h>
#include <lsp/types.h>
#include <string>
#include <vector>

namespace lbx::lsp {

std::vector<std::string> semanticTokenTypes(bool cpp = false);
struct MappedToken { ::lsp::Uint line, column, length, kind; };
std::vector<::lsp::Uint> encodeMappedTokens(std::vector<MappedToken> tokens);
std::vector<::lsp::Uint> mergeSemanticTokens(const std::vector<::lsp::Uint>& lbx, const std::vector<::lsp::Uint>& cpp);
std::vector<::lsp::Uint> encodeSemanticTokens(const tooling::Analysis&);

} // namespace lbx::lsp
