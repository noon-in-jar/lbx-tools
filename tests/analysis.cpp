#include "analysis.h"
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
        auto result = lbx_tools::analyze(uri, "return <A title=\"\xc3\xa9\xf0\x9f\x98\x80\">x\r\ny</A>;", lbx::Profile::core);
        require(result.diagnostics.empty(), "valid markup diagnosed");
        require(result.semanticTokens.size() % 5 == 0 && !result.semanticTokens.empty(), "token encoding");
        lsp::Uint line = 0, col = 0;
        bool quoted = false, firstText = false, secondText = false;
        for (std::size_t i = 0; i < result.semanticTokens.size(); i += 5) {
            auto d = result.semanticTokens[i];
            line += d;
            col = d ? result.semanticTokens[i + 1] : col + result.semanticTokens[i + 1];
            auto len = result.semanticTokens[i + 2], type = result.semanticTokens[i + 3];
            require(len > 0 && type < lbx_tools::semanticTokenTypes().size(), "invalid token");
            if (line == 0 && col == 16 && len == 5 && type == 2) quoted = true;
            if (line == 0 && col == 22 && len == 1 && type == 2) firstText = true;
            if (line == 1 && col == 0 && len == 1 && type == 2) secondText = true;
        }
        require(quoted && firstText && secondText, "Unicode/CRLF token positions");
        auto bad = lbx_tools::analyze(uri, "\xc3\xa9\xf0\x9f\x98\x80\xff", lbx::Profile::core);
        require(bad.diagnostics.size() == 1 && bad.semanticTokens.empty(), "invalid UTF-8 recovery");
        auto p = bad.diagnostics[0].range;
        require(p.start.line == 0 && p.start.character == 3 && p.end.character == 3,
                "invalid UTF-8 zero-width location");
        auto cpp = lbx_tools::analyze(uri, "int value = 42; // native\n", lbx::Profile::core);
        require(cpp.semanticTokens.empty(), "opaque native C++ highlighted");
        auto edit = lbx_tools::analyze(uri, "return <A></B>;", lbx::Profile::core);
        require(!edit.diagnostics.empty(), "broken markup not diagnosed");
        const auto& mismatch = edit.diagnostics.at(0);
        require(mismatch.range.start.line == 0 && mismatch.range.start.character == 10 &&
                mismatch.range.end.character == 14, "ASCII mismatch range");
        require(mismatch.relatedInformation && !mismatch.relatedInformation->empty(), "missing opening-tag note");
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
