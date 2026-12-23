#pragma once

#include <lbx/parser.h>
#include <lbx/source.h>
#include <lbx/token.h>
#include <string>
#include <string_view>
#include <vector>

namespace lbx::tooling {

// Owns the compiler's recovered syntax tree, diagnostics and original token
// spellings. SourceFile owns the valid UTF-8 input (or its valid prefix after
// an encoding error), and is the authoritative position converter.
struct Analysis {
    ParseResult syntax;
    std::vector<Token> tokens;
    SourceFile source;
    bool completeSource;
};

// The name is an identifier, not a path to open. No result retains views of text.
Analysis analyze(std::string name, std::string_view text, Profile profile = Profile::core);

} // namespace lbx::tooling
