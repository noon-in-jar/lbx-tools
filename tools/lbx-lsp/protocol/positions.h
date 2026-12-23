#pragma once
#include <lbx/source.h>
#include <lsp/types.h>

namespace lbx::lsp {

::lsp::Position position(const SourceFile& source, std::size_t byte);
::lsp::Range range(const SourceFile& source, Range r);

} // namespace lbx::lsp
