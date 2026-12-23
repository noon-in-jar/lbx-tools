#include "capabilities.h"
#include "features/semantic_tokens.h"

namespace lbx::lsp {

::lsp::InitializeResult initializationResult() {
    return {
        .capabilities = {
            .positionEncoding = ::lsp::PositionEncodingKind::UTF16,
            .textDocumentSync = ::lsp::TextDocumentSyncOptions{
                .openClose = true, .change = ::lsp::TextDocumentSyncKind::Full},
            .semanticTokensProvider = ::lsp::SemanticTokensOptions{
                .legend = {.tokenTypes = semanticTokenTypes(), .tokenModifiers = {}},
                .full = true},
        },
        .serverInfo = ::lsp::ServerInfo{.name = "lbx-lsp", .version = LBX_TOOLS_VERSION},
    };
}

} // namespace lbx::lsp
