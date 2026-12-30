#include "capabilities.h"
#include "features/semantic_tokens.h"

namespace lbx::lsp {

::lsp::InitializeResult initializationResult(bool cpp) {
    ::lsp::InitializeResult result{
        .capabilities = {
            .positionEncoding = ::lsp::PositionEncodingKind::UTF16,
            .textDocumentSync = ::lsp::TextDocumentSyncOptions{
                .openClose = true, .change = ::lsp::TextDocumentSyncKind::Full},
            .semanticTokensProvider = ::lsp::SemanticTokensOptions{
                .legend = {.tokenTypes = semanticTokenTypes(cpp), .tokenModifiers = {}},
                .full = true},
        },
        .serverInfo = ::lsp::ServerInfo{.name = "lbx-lsp", .version = LBX_TOOLS_VERSION},
    };
    if (cpp) {
        result.capabilities.hoverProvider = true;
        result.capabilities.completionProvider = ::lsp::CompletionOptions{};
        result.capabilities.definitionProvider = true;
        result.capabilities.referencesProvider = true;
    }
    return result;
}

} // namespace lbx::lsp
