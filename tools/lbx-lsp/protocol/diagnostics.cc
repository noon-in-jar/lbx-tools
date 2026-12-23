#include "diagnostics.h"
#include "positions.h"
#include <utility>

namespace lbx::lsp {
namespace {
::lsp::DiagnosticSeverity severity(::lbx::Severity s) {
    switch (s) {
        case ::lbx::Severity::error: return ::lsp::DiagnosticSeverity::Error;
        case ::lbx::Severity::warning: return ::lsp::DiagnosticSeverity::Warning;
        case ::lbx::Severity::note: return ::lsp::DiagnosticSeverity::Information;
    }
    return ::lsp::DiagnosticSeverity::Error;
}

::lsp::Diagnostic diagnostic(const ::lsp::DocumentUri& uri, const ::lbx::SourceFile& source,
                           const ::lbx::Diagnostic& d) {
    ::lsp::Diagnostic out{.range = range(source, d.range), .message = d.message,
                        .severity = severity(d.severity), .code = d.code, .source = "lbx"};
    if (!d.notes.empty()) {
        out.relatedInformation.emplace();
        for (const auto& note : d.notes)
            out.relatedInformation->push_back({.location = {.uri = uri, .range = range(source, note.range)},
                                               .message = note.message});
    }
    return out;
}

} // namespace

std::vector<::lsp::Diagnostic> diagnostics(const ::lsp::DocumentUri& uri, const tooling::Analysis& analysis) {
    std::vector<::lsp::Diagnostic> out;
    for (const auto& d : analysis.syntax.diagnostics) {
        // An encoding failure has only a valid prefix, not a complete UTF-16
        // map; report its first invalid byte as a zero-width location there.
        if (!analysis.completeSource && d.code != "LBX1008") continue;
        auto converted = diagnostic(uri, analysis.source, d);
        if (!analysis.completeSource) converted.range.end = converted.range.start;
        out.push_back(std::move(converted));
        if (!analysis.completeSource) break;
    }
    return out;
}

} // namespace lbx::lsp
