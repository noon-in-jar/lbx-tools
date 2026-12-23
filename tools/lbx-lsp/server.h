#pragma once

#include <lbx/tooling/document.h>
#include <lsp/server_endpoint.h>
#include <unordered_map>

namespace lbx::lsp {

class Server {
public:
    Server(::lsp::io::Stream& stream, Profile profile);
    int run();

private:
    ::lsp::ServerEndpoint endpoint_;
    const Profile profile_;
    // Preserve the framework's URI equality/hash behavior. The shared
    // document library is independent of URI and editor types.
    std::unordered_map<::lsp::DocumentUri, tooling::Document> documents_;
    bool shutdown_ = false, exit_ = false;

    void didOpen(::lsp::DidOpenTextDocumentParams&&);
    void didChange(::lsp::DidChangeTextDocumentParams&&);
    void didClose(::lsp::DidCloseTextDocumentParams&&);
    ::lsp::TextDocumentSemanticTokensFullResult semanticTokens(const ::lsp::SemanticTokensParams&);
    void publishDiagnostics(const ::lsp::DocumentUri&, const tooling::DocumentSnapshot&);
};

} // namespace lbx::lsp
