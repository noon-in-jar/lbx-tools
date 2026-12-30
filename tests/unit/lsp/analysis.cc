#include <lbx/tooling/analysis.h>
#include "protocol/diagnostics.h"
#include "features/semantic_tokens.h"
#include "protocol/positions.h"
#include "options.h"
#include "clangd/projection.h"
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
}
int main() {
    try {
        auto uri = lsp::DocumentUri::parse("file:///a%20b.lbx");
        auto result = lbx::tooling::analyze(uri.toString(), "return <A title=\"\xc3\xa9\xf0\x9f\x98\x80\">x\r\ny</A>;", lbx::Profile::core);
        auto tokens = lbx::lsp::encodeSemanticTokens(result);
        require(lbx::lsp::diagnostics(uri, result).empty(), "valid markup diagnosed");
        require(tokens.size() % 5 == 0 && !tokens.empty(), "token encoding");
        lsp::Uint line = 0, col = 0;
        bool quoted = false, firstText = false, secondText = false;
        for (std::size_t i = 0; i < tokens.size(); i += 5) {
            auto d = tokens[i];
            line += d;
            col = d ? tokens[i + 1] : col + tokens[i + 1];
            auto len = tokens[i + 2], type = tokens[i + 3];
            require(len > 0 && type < lbx::lsp::semanticTokenTypes().size(), "invalid token");
            if (line == 0 && col == 16 && len == 5 && type == 2) quoted = true;
            if (line == 0 && col == 22 && len == 1 && type == 2) firstText = true;
            if (line == 1 && col == 0 && len == 1 && type == 2) secondText = true;
        }
        require(quoted && firstText && secondText, "Unicode/CRLF token positions");
        auto bad = lbx::tooling::analyze(uri.toString(), "\xc3\xa9\xf0\x9f\x98\x80\xff", lbx::Profile::core);
        auto ds = lbx::lsp::diagnostics(uri, bad);
        require(ds.size() == 1 && lbx::lsp::encodeSemanticTokens(bad).empty(), "invalid UTF-8 recovery");
        auto p = ds[0].range;
        require(p.start.line == 0 && p.start.character == 3 && p.end.character == 3,
                "invalid UTF-8 zero-width location");
        auto cpp = lbx::tooling::analyze(uri.toString(), "int value = 42; // native\n", lbx::Profile::core);
        require(lbx::lsp::encodeSemanticTokens(cpp).empty(), "opaque native C++ highlighted");
        auto edit = lbx::tooling::analyze(uri.toString(), "return <A></B>;", lbx::Profile::core);
        auto errors = lbx::lsp::diagnostics(uri, edit);
        require(!errors.empty(), "broken markup not diagnosed");
        const auto& mismatch = errors.at(0);
        require(mismatch.range.start.line == 0 && mismatch.range.start.character == 10 &&
                mismatch.range.end.character == 14, "ASCII mismatch range");
        require(mismatch.relatedInformation && !mismatch.relatedInformation->empty(), "missing opening-tag note");
        lbx::SourceFile source("", "a\xc3\xa9\xf0\x9f\x98\x80\r\nb");
        require(lbx::lsp::position(source, 2).character == 1, "mid-scalar range clamp");
        require(lbx::lsp::position(source, 9).line == 1, "CRLF line mapping");
        // A non-BMP character and CRLF precede an LBX transformation. Native
        // ranges in and after it must round-trip in UTF-16 original coordinates.
        const std::string mixed = "// emoji \xf0\x9f\x98\x80\r\nint n=1; auto a=<Card value={n}/>; int x=n;";
        lbx::tooling::DocumentSnapshot snapshot(uri.toString(), 9, mixed);
        auto projected = lbx::lsp::cpp::Projection::create(uri, lsp::DocumentUri::parse("file:///a.lbx.cc"), 22, snapshot);
        require(projected.has_value(), "valid C++ projection");
        auto checkMapping = [&](std::size_t byte) {
            auto original = lbx::lsp::position(projected->original, byte);
            auto generated = projected->toGenerated(original);
            require(generated.has_value(), "native point unmapped");
            auto end = *generated; ++end.character;
            auto roundtrip = projected->toOriginal({*generated, end});
            require(roundtrip && roundtrip->start.line == original.line && roundtrip->start.character == original.character,
                    "native position did not round-trip");
        };
        checkMapping(mixed.find("{n}")+1);
        checkMapping(mixed.rfind("n;"));
        require(!projected->toGenerated(lbx::lsp::position(projected->original,mixed.find("Card")+1)), "markup incorrectly forwarded");
        lbx::tooling::DocumentSnapshot malformed(uri.toString(), 10, "return <A></B>;");
        require(!lbx::lsp::cpp::Projection::create(uri, projected->generatedUri, 23, malformed), "malformed markup translated");
        require(lbx::lsp::semanticTokenTypes() == std::vector<std::string>{"type", "property", "string", "comment", "operator", "keyword"}, "legend changed");
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
