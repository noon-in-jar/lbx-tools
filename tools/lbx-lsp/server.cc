#include "server.h"
#include "capabilities.h"
#include <cstdlib>
#include <string_view>
#include <utility>

namespace lbx::lsp {

Server::Server(::lsp::io::Stream& stream, const Options& options)
    : endpoint_(stream), profile_(options.profile),
      cpp_(options.clangd, options.compileCommandsDirectory, [this](auto p) {
          endpoint_.textDocumentPublishDiagnostics(p);
      }) {
    endpoint_.setLogHook([](std::string_view, std::string_view) {});
    // All handlers remain synchronous on the framework's message loop.
    endpoint_
        .onInitialize([this](const ::lsp::InitializeParams& p) { return initializationResult(cpp_.start(p)); })
        .onInitialized([](const ::lsp::InitializedParams&) {})
        .onTextDocumentDidOpen([this](::lsp::DidOpenTextDocumentParams&& p) { didOpen(std::move(p)); })
        .onTextDocumentDidChange([this](::lsp::DidChangeTextDocumentParams&& p) { didChange(std::move(p)); })
        .onTextDocumentDidClose([this](::lsp::DidCloseTextDocumentParams&& p) { didClose(std::move(p)); })
        .onTextDocumentSemanticTokensFull([this](const ::lsp::SemanticTokensParams& p) { return semanticTokens(p); })
        .onShutdown([this]() -> ::lsp::ShutdownResult {
            cpp_.stop();
            documents_.clear();
            shutdown_ = true;
            return {};
        })
        .onExit([this] { exit_ = true; });
    for (const auto* method : {"textDocument/hover", "textDocument/completion", "textDocument/definition", "textDocument/references"})
        endpoint_.onCustomRequest(method, [this, method](::lsp::json::Value p) {
            if (shutdown_) throw ::lsp::RequestError(::lsp::MessageError::InvalidRequest, "Server has received shutdown request");
            if (!endpoint_.isInitialized()) throw ::lsp::RequestError(::lsp::MessageError::ServerNotInitialized, "Server not initialized");
            return cpp_.request(method, std::move(p));
        });
}

int Server::run() {
    endpoint_.runMessageLoop();
    return shutdown_ && exit_ ? EXIT_SUCCESS : EXIT_FAILURE;
}

} // namespace lbx::lsp
