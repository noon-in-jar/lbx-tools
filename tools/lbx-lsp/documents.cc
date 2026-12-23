#include "server.h"
#include "features/semantic_tokens.h"
#include "protocol/diagnostics.h"
#include <utility>
#include <variant>

namespace lbx::lsp {

void Server::didOpen(::lsp::DidOpenTextDocumentParams&& p) {
    const auto& uri = p.textDocument.uri;
    if (!uri.isValid()) return;
    // URI identifies the editor snapshot; it never triggers filesystem access.
    auto [it, inserted] = documents_.try_emplace(uri, uri.toString(), p.textDocument.version,
                                                std::move(p.textDocument.text), profile_);
    if (inserted) publishDiagnostics(uri, it->second.snapshot());
}

void Server::didChange(::lsp::DidChangeTextDocumentParams&& p) {
    const auto& uri = p.textDocument.uri;
    auto it = documents_.find(uri);
    if (it == documents_.end() || p.textDocument.version <= it->second.snapshot().version() ||
        p.contentChanges.empty()) return;
    // Full synchronization was negotiated; validate every change and apply
    // only the final full replacement, publishing one current snapshot.
    for (const auto& c : p.contentChanges)
        if (!std::holds_alternative<::lsp::TextDocumentContentChangeWholeDocument>(c)) return;
    auto& change = std::get<::lsp::TextDocumentContentChangeWholeDocument>(p.contentChanges.back());
    if (it->second.replace(p.textDocument.version, std::move(change.text)))
        publishDiagnostics(uri, it->second.snapshot());
}

void Server::didClose(::lsp::DidCloseTextDocumentParams&& p) {
    if (documents_.erase(p.textDocument.uri))
        endpoint_.textDocumentPublishDiagnostics({.uri = p.textDocument.uri, .diagnostics = {}});
}

void Server::publishDiagnostics(const ::lsp::DocumentUri& uri, const tooling::DocumentSnapshot& snapshot) {
    endpoint_.textDocumentPublishDiagnostics({.uri = uri, .diagnostics = diagnostics(uri, snapshot.analysis()),
                                             .version = static_cast<::lsp::Int>(snapshot.version())});
}

::lsp::TextDocumentSemanticTokensFullResult Server::semanticTokens(const ::lsp::SemanticTokensParams& p) {
    const auto it = documents_.find(p.textDocument.uri);
    if (it == documents_.end()) return nullptr;
    return ::lsp::SemanticTokens{.data = encodeSemanticTokens(it->second.snapshot().analysis())};
}

} // namespace lbx::lsp
