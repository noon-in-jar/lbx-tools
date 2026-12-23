#include <lbx/tooling/analysis.h>
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace lbx::tooling {

Analysis analyze(std::string name, std::string_view text, Profile profile) {
    auto parsed = parseTolerant(text, profile);
    // Compiler validation precedes syntax parsing. Keep its diagnostics and
    // expose only the mappable valid prefix when UTF-8 is malformed.
    auto encoding = std::find_if(parsed.diagnostics.begin(), parsed.diagnostics.end(),
                                 [](const Diagnostic& d) { return d.code == "LBX1008"; });
    if (encoding != parsed.diagnostics.end()) {
        auto prefix = std::string(text.substr(0, encoding->range.begin.offset));
        return {std::move(parsed), {}, SourceFile(std::move(name), std::move(prefix)), false};
    }
    std::vector<Token> tokens;
    try {
        tokens = tokenize(text, parsed.unit);
    } catch (const std::invalid_argument&) {
        // Incomplete recovery trees may have no usable tokenization. Retain the
        // parsed tree and compiler diagnostics for callers that can use them.
    } catch (const std::out_of_range&) {
    } catch (const Diagnostic&) {
    }
    return {std::move(parsed), std::move(tokens), SourceFile(std::move(name), std::string(text)), true};
}

} // namespace lbx::tooling
