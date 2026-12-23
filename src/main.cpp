#include "analysis.h"

#include <lsp/error.h>
#include <lsp/io/stream.h>
#include <lsp/server_endpoint.h>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

// The framework's protocol framing and typed dispatch are used unchanged.
// This small stream adapter treats EOF/truncated frames as an error rather
// than letting the framework's example stdio reader silently return short data.
class StdioStream final : public lsp::io::Stream {
public:
    StdioStream() {
#ifdef _WIN32
        if (_setmode(_fileno(stdin), _O_BINARY) < 0 || _setmode(_fileno(stdout), _O_BINARY) < 0)
            throw lsp::io::Error("cannot set binary standard IO mode");
#endif
    }
    void read(char* buffer, std::size_t size) override {
        if (size && std::fread(buffer, 1, size, stdin) != size)
            throw lsp::io::Error("standard input closed or truncated");
    }
    void write(const char* buffer, std::size_t size) override {
        if ((size && std::fwrite(buffer, 1, size, stdout) != size) || std::fflush(stdout) != 0)
            throw lsp::io::Error("standard output write failed");
    }
};

struct Document {
    lsp::Int version;
    std::string text;
    lbx::Profile profile;
    lbx_tools::Analysis analysis;
};

class Server {
public:
    Server(lsp::io::Stream& stream, lbx::Profile profile) : endpoint_(stream), profile_(profile) {
        endpoint_.setLogHook([](std::string_view, std::string_view) {});
        endpoint_
            .onInitialize([](const lsp::InitializeParams&) -> lsp::InitializeResult {
                return {
                    .capabilities = {
                        .positionEncoding = lsp::PositionEncodingKind::UTF16,
                        .textDocumentSync = lsp::TextDocumentSyncOptions{
                            .openClose = true, .change = lsp::TextDocumentSyncKind::Full},
                        .semanticTokensProvider = lsp::SemanticTokensOptions{
                            .legend = {.tokenTypes = lbx_tools::semanticTokenTypes(), .tokenModifiers = {}},
                            .full = true},
                    },
                    .serverInfo = lsp::ServerInfo{.name = "lbx-lsp", .version = "0.1.0"},
                };
            })
            .onInitialized([](const lsp::InitializedParams&) {})
            .onTextDocumentDidOpen([this](lsp::DidOpenTextDocumentParams&& p) {
                const auto& uri = p.textDocument.uri;
                if (!uri.isValid() || documents_.contains(uri)) return;
                replace(uri, p.textDocument.version, std::move(p.textDocument.text), profile_);
            })
            .onTextDocumentDidChange([this](lsp::DidChangeTextDocumentParams&& p) {
                const auto& uri = p.textDocument.uri;
                auto it = documents_.find(uri);
                if (it == documents_.end() || p.textDocument.version <= it->second.version ||
                    p.contentChanges.empty()) return;
                // Full synchronization was negotiated. Reject ranged edits and
                // apply the final full replacement only, publishing one snapshot.
                for (const auto& c : p.contentChanges)
                    if (!std::holds_alternative<lsp::TextDocumentContentChangeWholeDocument>(c)) return;
                auto& change = std::get<lsp::TextDocumentContentChangeWholeDocument>(p.contentChanges.back());
                replace(uri, p.textDocument.version, std::move(change.text), it->second.profile);
            })
            .onTextDocumentDidClose([this](lsp::DidCloseTextDocumentParams&& p) {
                if (documents_.erase(p.textDocument.uri))
                    endpoint_.textDocumentPublishDiagnostics({.uri = p.textDocument.uri, .diagnostics = {}});
            })
            .onTextDocumentSemanticTokensFull([this](const lsp::SemanticTokensParams& p)
                                                -> lsp::TextDocumentSemanticTokensFullResult {
                auto it = documents_.find(p.textDocument.uri);
                if (it == documents_.end()) return nullptr;
                return lsp::SemanticTokens{.data = it->second.analysis.semanticTokens};
            })
            .onShutdown([this]() -> lsp::ShutdownResult {
                documents_.clear();
                shutdown_ = true;
                return {};
            })
            .onExit([this] { exit_ = true; });
    }

    int run() {
        endpoint_.runMessageLoop();
        return shutdown_ && exit_ ? EXIT_SUCCESS : EXIT_FAILURE;
    }

private:
    lsp::ServerEndpoint endpoint_;
    const lbx::Profile profile_;
    std::unordered_map<lsp::DocumentUri, Document> documents_;
    bool shutdown_ = false, exit_ = false;

    void replace(const lsp::DocumentUri& uri, lsp::Int version, std::string text, lbx::Profile profile) {
        // Every handler is synchronous on the framework's message loop. Parsing
        // and publication complete before the next change, so no worker can
        // publish results for a superseded version. URI is only an identifier;
        // no disk access is performed even for remote or non-file URIs.
        auto result = lbx_tools::analyze(uri, text, profile);
        auto& current = documents_.insert_or_assign(uri,
            Document{version, std::move(text), profile, std::move(result)}).first->second;
        endpoint_.textDocumentPublishDiagnostics({.uri = uri, .diagnostics = current.analysis.diagnostics,
                                                  .version = current.version});
    }
};

} // namespace

int main(int argc, char** argv) {
    try {
        auto profile = lbx::Profile::core;
        if (argc == 2 && std::string_view(argv[1]) == "--help") {
            std::cerr << "Usage: lbx-lsp [--profile core|ladybyte]\n";
            return EXIT_SUCCESS;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--profile") {
            const auto arg = std::string_view(argv[2]);
            if (arg == "ladybyte") profile = lbx::Profile::ladybyte;
            else if (arg != "core") throw std::invalid_argument("unknown LBX profile");
        } else if (argc != 1) {
            throw std::invalid_argument("Usage: lbx-lsp [--profile core|ladybyte]");
        }
        StdioStream stream;
        Server server(stream, profile);
        return server.run();
    } catch (const std::exception& e) {
        std::cerr << "lbx-lsp: " << e.what() << '\n';
        return EXIT_FAILURE;
    } catch (...) {
        std::cerr << "lbx-lsp: unexpected failure\n";
        return EXIT_FAILURE;
    }
}
