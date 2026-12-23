#include "analysis.h"

#include <lbx/compiler.h>
#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace lbx_tools {
namespace {

enum TokenType : lsp::Uint { Type, Property, String, Comment, Operator, Keyword };

std::optional<TokenType> tokenType(std::string_view kind) {
    if (kind == "component") return Type;
    if (kind == "attribute") return Property;
    if (kind == "string" || kind == "text") return String;
    if (kind == "comment") return Comment;
    if (kind == "punctuation") return Operator;
    if (kind == "style" || kind == "scopedStyle" || kind == "name") return Keyword;
    // Native C++, whitespace, and recovery errors intentionally remain uncolored.
    return std::nullopt;
}

lsp::Uint checkedUint(std::size_t n) {
    // LSP uinteger is restricted to [0, 2^31-1].
    if (n > 0x7fffffffu) throw std::out_of_range("LSP coordinate exceeds uinteger");
    return static_cast<lsp::Uint>(n);
}

lsp::Position position(const lbx::SourceFile& source, std::size_t byte) {
    // Compiler error spans may end inside a scalar; use its first byte instead.
    const auto& text = source.text();
    byte = std::min(byte, text.size());
    while (byte < text.size() && byte && (static_cast<unsigned char>(text[byte]) & 0xc0) == 0x80) --byte;
    auto p = source.utf16(byte);
    return {checkedUint(p.line), checkedUint(p.character)};
}

lsp::Range range(const lbx::SourceFile& source, lbx::Range r) {
    return {position(source, r.begin.offset), position(source, r.end.offset)};
}

lsp::DiagnosticSeverity severity(lbx::Severity s) {
    switch (s) {
        case lbx::Severity::error: return lsp::DiagnosticSeverity::Error;
        case lbx::Severity::warning: return lsp::DiagnosticSeverity::Warning;
        case lbx::Severity::note: return lsp::DiagnosticSeverity::Information;
    }
    return lsp::DiagnosticSeverity::Error;
}

lsp::Diagnostic diagnostic(const lsp::DocumentUri& uri, const lbx::SourceFile& source,
                           const lbx::Diagnostic& d) {
    lsp::Diagnostic out{.range = range(source, d.range), .message = d.message,
                        .severity = severity(d.severity), .code = d.code, .source = "lbx"};
    if (!d.notes.empty()) {
        out.relatedInformation.emplace();
        for (const auto& note : d.notes)
            out.relatedInformation->push_back({.location = {.uri = uri, .range = range(source, note.range)},
                                               .message = note.message});
    }
    return out;
}

std::vector<lsp::Uint> encodeTokens(const lbx::SourceFile& source, const std::vector<lbx::Token>& tokens) {
    std::vector<lsp::Uint> data;
    lsp::Uint lastLine = 0, lastColumn = 0, lastEnd = 0;
    const auto& text = source.text();
    // The compiler's lossless stream is ordered and non-overlapping.
    for (const auto& t : tokens) {
        auto type = tokenType(t.kind);
        if (!type) continue;
        auto begin = t.range.begin.offset, end = t.range.end.offset;
        if (begin > end || end > text.size()) continue;
        // Split multiline tokens. Do not color CRLF or LF bytes.
        while (begin < end) {
            auto newline = text.find('\n', begin);
            auto segmentEnd = std::min(newline, end);
            if (newline != std::string::npos && segmentEnd == newline && segmentEnd > begin &&
                text[segmentEnd - 1] == '\r') --segmentEnd;
            // A span may end at CR within a CRLF. SourceFile handles this boundary.
            if (segmentEnd > begin) {
                auto a = position(source, begin), b = position(source, segmentEnd);
                if (a.line == b.line && b.character > a.character &&
                    (a.line > lastLine || (a.line == lastLine && a.character >= lastEnd))) {
                    const auto deltaLine = a.line - lastLine;
                    const auto deltaStart = deltaLine ? a.character : a.character - lastColumn;
                    data.insert(data.end(), {deltaLine, deltaStart, b.character - a.character,
                                             static_cast<lsp::Uint>(*type), 0});
                    lastLine = a.line;
                    lastColumn = a.character;
                    lastEnd = b.character;
                }
            }
            if (newline == std::string::npos || newline >= end) break;
            begin = newline + 1;
        }
    }
    return data;
}

} // namespace

std::vector<std::string> semanticTokenTypes() {
    return {"type", "property", "string", "comment", "operator", "keyword"};
}

Analysis analyze(const lsp::DocumentUri& uri, const std::string& text, lbx::Profile profile) {
    Analysis out;
    auto parsed = lbx::parseTolerant(text, profile);
    // Invalid UTF-8 has no complete UTF-16 mapping. The compiler points to the
    // first invalid byte; map the valid prefix and publish a zero-width range there.
    auto encoding = std::find_if(parsed.diagnostics.begin(), parsed.diagnostics.end(),
                                 [](const lbx::Diagnostic& d) { return d.code == "LBX1008"; });
    if (encoding != parsed.diagnostics.end()) {
        const auto prefix = text.substr(0, encoding->range.begin.offset);
        const lbx::SourceFile source(uri.toString(), prefix);
        auto d = diagnostic(uri, source, *encoding);
        d.range.end = d.range.start;
        out.diagnostics.push_back(std::move(d));
        return out;
    }
    const lbx::SourceFile source(uri.toString(), text);
    for (const auto& d : parsed.diagnostics) out.diagnostics.push_back(diagnostic(uri, source, d));
    try {
        out.semanticTokens = encodeTokens(source, lbx::tokenize(text, parsed.unit));
    } catch (const std::invalid_argument&) {
        // An incomplete recovery tree need not expose valid markup token ranges.
        // Keep compiler diagnostics; an empty semantic-token response is legal.
        out.semanticTokens.clear();
    } catch (const std::out_of_range&) {
        out.semanticTokens.clear();
    } catch (const lbx::Diagnostic&) {
        out.semanticTokens.clear();
    }
    return out;
}

} // namespace lbx_tools
