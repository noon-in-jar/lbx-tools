#pragma once
#include <lbx/tooling/analysis.h>
#include <lsp/types.h>
#include <vector>

namespace lbx::lsp {

std::vector<::lsp::Diagnostic> diagnostics(const ::lsp::DocumentUri&, const tooling::Analysis&);

} // namespace lbx::lsp
