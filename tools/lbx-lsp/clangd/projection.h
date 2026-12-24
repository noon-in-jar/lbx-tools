#pragma once
#include <lbx/codegen.h>
#include <lbx/tooling/document.h>
#include <lsp/types.h>
#include <optional>
namespace lbx::lsp::cpp {
// Immutable original/generated UTF-8 snapshot, both converted to LSP UTF-16.
struct Projection {
    ::lsp::DocumentUri originalUri, generatedUri;
    int version, originalVersion;
    SourceFile original, generated;
    SourceMap map;
    static std::optional<Projection> create(const ::lsp::DocumentUri&, const ::lsp::DocumentUri&, int version,
                                            const tooling::DocumentSnapshot&);
    std::optional<::lsp::Position> toGenerated(::lsp::Position) const;
    std::optional<::lsp::Range> toOriginal(::lsp::Range, bool nativeOnly = true) const;
};
} // namespace lbx::lsp::cpp
