#include "server.h"
#include "capabilities.h"
#include <cstdlib>
#include <string_view>
#include <utility>

namespace lbx::lsp {

Server::Server(::lsp::io::Stream& stream, Profile profile) : endpoint_(stream), profile_(profile) {
    endpoint_.setLogHook([](std::string_view, std::string_view) {});
    // All handlers remain synchronous on the framework's message loop.
    endpoint_
        .onInitialize([](const ::lsp::InitializeParams&) { return initializationResult(); })
        .onInitialized([](const ::lsp::InitializedParams&) {})
        .onTextDocumentDidOpen([this](::lsp::DidOpenTextDocumentParams&& p) { didOpen(std::move(p)); })
        .onTextDocumentDidChange([this](::lsp::DidChangeTextDocumentParams&& p) { didChange(std::move(p)); })
        .onTextDocumentDidClose([this](::lsp::DidCloseTextDocumentParams&& p) { didClose(std::move(p)); })
        .onTextDocumentSemanticTokensFull([this](const ::lsp::SemanticTokensParams& p) { return semanticTokens(p); })
        .onShutdown([this]() -> ::lsp::ShutdownResult {
            documents_.clear();
            shutdown_ = true;
            return {};
        })
        .onExit([this] { exit_ = true; });
}

int Server::run() {
    endpoint_.runMessageLoop();
    return shutdown_ && exit_ ? EXIT_SUCCESS : EXIT_FAILURE;
}

} // namespace lbx::lsp
