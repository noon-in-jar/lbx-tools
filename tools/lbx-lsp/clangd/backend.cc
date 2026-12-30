#include "backend.h"
#ifdef LBX_WASM_CLANGD
#include "wasm/bridge.h"
#endif
#include "paths.h"
#include "features/semantic_tokens.h"
#include <lsp/endpoint_base.h>
#include <lsp/process.h>
#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#if defined(LSP_PROCESS_POSIX)
#include <signal.h>
#elif defined(LSP_PROCESS_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
namespace lbx::lsp::cpp {
namespace j = ::lsp::json;
#if defined(LSP_PROCESS_UNSUPPORTED) && !defined(LBX_WASM_CLANGD)
// Hosts such as WebAssembly can publish LBX diagnostics without a subprocess.
using ::lsp::DocumentUri;
using j::Value;
struct Backend::Impl {
    Publish publish;
    static constexpr bool alive = false;
    Impl(std::string, std::string, Publish p) : publish(std::move(p)) {}
    bool start(const ::lsp::InitializeParams&) { return false; }
    void stop() {}
    void sync(const DocumentUri& uri, const tooling::DocumentSnapshot& snapshot,
              std::vector<::lsp::Diagnostic> diagnostics) {
        publish({.uri = uri, .diagnostics = std::move(diagnostics),
                 .version = static_cast<int>(snapshot.version())});
    }
    void close(const DocumentUri& uri) { publish({.uri = uri, .diagnostics = {}}); }
    std::vector<::lsp::Uint> tokens(const DocumentUri&) { return {}; }
    Value request(std::string_view, Value) { return nullptr; }
};
#else
namespace {
using j::Array;
using j::Object;
using j::Value;
using ::lsp::DocumentUri;
using ::lsp::Position;
using ::lsp::Range;
Value point(Position p) {
    return Object{{"line", p.line}, {"character", p.character}};
}
Value span(Range r) {
    return Object{{"start", point(r.start)}, {"end", point(r.end)}};
}
template <class T> T read(Value value) {
    T result{};
    ::lsp::fromJson(std::move(value), result);
    return result;
}
Value doc(const DocumentUri& uri) {
    return Object{{"uri", uri.toString()}};
}
std::string utf8(const std::filesystem::path& p) {
    auto s = p.generic_u8string();
    return {s.begin(), s.end()};
}
} // namespace
struct Backend::Impl {
    struct Entry {
        Projection projection;
        std::vector<::lsp::Diagnostic> native;
    };
    std::string executable, directory;
    Publish publish;
    std::unique_ptr<Paths> paths;
#ifdef LBX_WASM_CLANGD
    bool alive = false;
#else
    std::unique_ptr<::lsp::Process> process;
    std::unique_ptr<::lsp::EndpointBase> endpoint;
    std::thread reader, stderrReader;
    std::atomic<bool> alive{false}, draining{false}, readerDone{false};
#endif
    std::mutex mutex;
    std::unordered_map<DocumentUri, Entry> entries;
    std::unordered_set<DocumentUri> generatedHistory;
    std::vector<std::string> legend;
    int version = 0;
    Impl(std::string e, std::string d, Publish p)
        : executable(std::move(e)), directory(std::move(d)), publish(std::move(p)) {}
    ~Impl() {
        stop();
    }

    Value call(std::string_view method, const Value& params, int timeout = 2500) {
        if (!alive) return nullptr;
#ifdef LBX_WASM_CLANGD
        return wasm::rpc(method, params, timeout);
#else
        try {
            auto pending =
                endpoint->messageHandler().sendCustomRequest<::lsp::GenericRequest>(method, params);
            if (pending.wait(timeout)) return pending.get();
            if (const auto* id = std::get_if<j::Integer>(&pending.requestId()))
                endpoint->customNotification("$/cancelRequest", Object{{"id", *id}});
        } catch (...) {
        }
        return nullptr;
#endif
    }
    void notify(std::string_view method, const Value& params) {
        if (!alive) return;
#ifdef LBX_WASM_CLANGD
        wasm::rpc(method, params);
#else
        try {
            endpoint->customNotification(method, params);
        } catch (...) {
            alive = false;
        }
#endif
    }
    bool start(const ::lsp::InitializeParams& p) {
        if (executable.empty()) return false;
        try {
            DocumentUri root;
            if (!p.rootUri.isNull())
                root = p.rootUri.value();
            else if (p.workspaceFolders && !p.workspaceFolders->isNull() &&
                     p.workspaceFolders->value().size() == 1)
                root = p.workspaceFolders->value().front().uri;
            paths = std::make_unique<Paths>(root, directory);
            std::vector<std::string> args{"--log=error", "--background-index=false", "--clang-tidy=false",
                                         "--header-insertion=never"};
            if (!paths->databaseDirectory().empty())
                args.push_back("--compile-commands-dir=" + utf8(paths->databaseDirectory()));
            std::cerr << "lbx-lsp: clangd=" << executable << " compile database="
                      << (paths->databaseDirectory().empty() ? "<clangd fallback>" : utf8(paths->databaseDirectory())) << '\n';
#ifdef LBX_WASM_CLANGD
            if (executable != "clangd") return false;
            Array arguments;
            for (const auto& arg : args) arguments.emplace_back(arg);
            wasm::start(arguments, [this](Value value) { diagnostics(std::move(value)); });
            alive = true;
            const Value processId = nullptr;
#else
            process = std::make_unique<::lsp::Process>(::lsp::Process::start(executable, args));
            endpoint = std::make_unique<::lsp::EndpointBase>(process->stdIO());
            endpoint->onCustomNotification("textDocument/publishDiagnostics",
                                           [this](Value value) { diagnostics(std::move(value)); });
            endpoint->onCustomRequest("workspace/configuration", [](Value value) -> Value {
                try {
                    return Array(value.object().get("items").array().size(), nullptr);
                } catch (...) {
                    return Array{};
                }
            });
            alive = true;
            draining = true;
            reader = std::thread([this] {
                try {
                    endpoint->runMessageLoop();
                } catch (...) {
                }
                alive = false;
                // On an unexpected child failure clear only the backend diagnostics.
                {
                    std::lock_guard lock(mutex);
                    for (const auto& [uri, e] : entries) {
                        try {
                            publish({.uri = uri,
                                     .diagnostics = e.native,
                                     .version = e.projection.originalVersion});
                        } catch (...) {
                        }
                    }
                }
                readerDone = true;
            });
            stderrReader = std::thread([this] {
                while (draining) {
                    try {
                        auto s = process->readAvailableStdErr();
                        if (!s.empty()) std::cerr << "clangd: " << s;
                    } catch (...) {
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(25));
                }
            });
            const Value processId = ::lsp::Process::currentProcessId();
#endif
            Array tokenTypes;
            for (const auto& t : semanticTokenTypes(true))
                tokenTypes.emplace_back(t);
            auto response = call(
                "initialize",
                Object{{"processId", processId},
                       {"rootUri", root.isValid() ? Value(root.toString()) : Value(nullptr)},
                       {"capabilities",
                        Object{{"general", Object{{"positionEncodings", Array{"utf-16"}}}},
                               {"offsetEncoding", Array{"utf-16"}},
                               {"textDocument",
                                Object{{"publishDiagnostics",
                                        Object{{"versionSupport", true}, {"relatedInformation", true}}},
                                       {"semanticTokens", Object{{"requests", Object{{"full", true}}},
                                                                 {"tokenTypes", std::move(tokenTypes)},
                                                                 {"tokenModifiers", Array{}},
                                                                 {"formats", Array{"relative"}}}},
                                       {"completion", Object{{"completionItem",
                                                              Object{{"snippetSupport", false},
                                                                     {"insertReplaceSupport", false}}}}}}}}},
                       {"initializationOptions", Object{{"fallbackFlags", Array{"-std=c++23"}}}}},
                5000);
            auto& cap = response.object().get("capabilities").object();
            if (auto* offset = response.object().find("offsetEncoding");
                offset && offset->string() != "utf-16")
                throw std::runtime_error("unexpected clangd encoding");
            if (auto* offset = cap.find("positionEncoding"); offset && offset->string() != "utf-16")
                throw std::runtime_error("unexpected clangd encoding");
            if (auto* sem = cap.find("semanticTokensProvider"))
                for (auto& t : sem->object().get("legend").object().get("tokenTypes").array())
                    legend.push_back(t.string());
            notify("initialized", Object{});
            return alive;
        } catch (const std::exception& e) {
            std::cerr << "lbx-lsp: clangd unavailable (" << e.what() << "); using LBX-only features\n";
            stop();
            return false;
        }
    }
    void stop() {
        {
            std::lock_guard lock(mutex);
            entries.clear();
        }
        if (alive) {
            (void)call("shutdown", nullptr, 500);
            notify("exit", nullptr);
        }
#ifdef LBX_WASM_CLANGD
        alive = false;
        wasm::stop();
#else
        draining = false;
        if (stderrReader.joinable()) stderrReader.join();
        // The pinned Process::terminate closes its pipes while a blocking read
        // may still be using them. Allow orderly exit, then signal only the child
        // process before joining the reader and disposing the owner of the pipes.
        for (int i = 0; reader.joinable() && !readerDone && i < 20; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        if (process && reader.joinable() && !readerDone) {
#if defined(LSP_PROCESS_POSIX)
            if (const auto pid = process->id(); pid > 0) ::kill(pid, SIGKILL);
#elif defined(LSP_PROCESS_WIN32)
            if (auto handle = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(process->id()))) {
                TerminateProcess(handle, 1);
                CloseHandle(handle);
            }
#endif
        }
        if (reader.joinable()) reader.join();
        if (process) {
            try {
                if (process->isRunning()) process->terminate();
            } catch (...) {
            }
        }
        alive = false;
        endpoint.reset();
        process.reset();
#endif
    }
    void sync(const DocumentUri& uri, const tooling::DocumentSnapshot& snapshot,
              std::vector<::lsp::Diagnostic> native) {
        auto projected =
            alive && paths ? Projection::create(uri, paths->shadow(uri), ++version, snapshot) : std::nullopt;
        std::optional<DocumentUri> closed;
        bool changing = false;
        Value message;
        {
            std::lock_guard lock(mutex);
            auto old = entries.find(uri);
            changing = projected && old != entries.end() &&
                       old->second.projection.generatedUri == projected->generatedUri;
            if (old != entries.end()) {
                if (!changing) closed = old->second.projection.generatedUri;
                entries.erase(old);
            }
            // Clear old C++ diagnostics before a matching projection can publish.
            publish({.uri = uri, .diagnostics = native, .version = static_cast<int>(snapshot.version())});
            if (projected) {
                auto& p = entries.emplace(uri, Entry{std::move(*projected), std::move(native)})
                              .first->second.projection;
                generatedHistory.insert(p.generatedUri);
                if (!changing) std::cerr << "lbx-lsp: C++ projection " << uri.toString()
                                         << " -> " << p.generatedUri.toString() << '\n';
                if (changing)
                    message = Object{
                        {"textDocument", Object{{"uri", p.generatedUri.toString()}, {"version", p.version}}},
                        {"contentChanges", Array{Object{{"text", p.generated.text()}}}}};
                else
                    message = Object{{"textDocument", Object{{"uri", p.generatedUri.toString()},
                                                             {"version", p.version},
                                                             {"languageId", "cpp"},
                                                             {"text", p.generated.text()}}}};
            }
        }
        // Never block a clangd write while holding the reader's snapshot lock.
        if (closed) notify("textDocument/didClose", Object{{"textDocument", doc(*closed)}});
        if (!message.isNull()) notify(changing ? "textDocument/didChange" : "textDocument/didOpen", message);
    }
    void close(const DocumentUri& uri) {
        std::optional<DocumentUri> closed;
        {
            std::lock_guard lock(mutex);
            auto old = entries.find(uri);
            if (old != entries.end()) {
                closed = old->second.projection.generatedUri;
                entries.erase(old);
            }
            publish({.uri = uri, .diagnostics = {}});
        }
        if (closed) notify("textDocument/didClose", Object{{"textDocument", doc(*closed)}});
    }
    const Projection* byGenerated(const DocumentUri& uri) const {
        for (auto& [_, e] : entries)
            if (sameGeneratedUri(e.projection.generatedUri, uri)) return &e.projection;
        return nullptr;
    }
    bool mapLocation(::lsp::Location& location) const {
        if (auto* p = byGenerated(location.uri)) {
            auto mapped = p->toOriginal(location.range, false);
            if (!mapped) return false;
            location.uri = p->originalUri;
            location.range = *mapped;
            return true;
        }
        auto s = location.uri.toString();
        return !generatedHistory.contains(location.uri) && !s.ends_with(".lbx.cc") &&
               !s.ends_with(".lbxh.hpp") && !s.ends_with(".lbxh");
    }
    void diagnostics(Value value) {
        try {
            auto p = read<::lsp::PublishDiagnosticsParams>(std::move(value));
            std::lock_guard lock(mutex);
            auto* projection = byGenerated(p.uri);
            if (!projection || !p.version || *p.version != projection->version) return;
            auto combined = entries.at(projection->originalUri).native;
            for (auto& d : p.diagnostics) {
                auto mapped = projection->toOriginal(d.range, false);
                if (!mapped) continue;
                d.range = *mapped;
                d.source = "clangd";
                d.data.reset();
                if (d.relatedInformation)
                    std::erase_if(*d.relatedInformation,
                                  [this](auto& i) { return !mapLocation(i.location); });
                combined.push_back(std::move(d));
            }
            publish({.uri = projection->originalUri,
                     .diagnostics = std::move(combined),
                     .version = projection->originalVersion});
        } catch (...) {
        }
    }
    std::optional<Projection> snapshot(const DocumentUri& uri) {
        std::lock_guard lock(mutex);
        if (auto it = entries.find(uri); it != entries.end()) return it->second.projection;
        return std::nullopt;
    }
    std::vector<::lsp::Uint> tokens(const DocumentUri& uri) {
        auto p = snapshot(uri);
        if (!p || legend.empty()) return {};
        auto result =
            call("textDocument/semanticTokens/full", Object{{"textDocument", doc(p->generatedUri)}});
        try {
            using U = ::lsp::Uint;
            const auto data = read<std::vector<U>>(result.object().get("data"));
            std::vector<MappedToken> mapped;
            const auto target = semanticTokenTypes(true);
            U line = 0, col = 0;
            for (std::size_t i = 0; i + 4 < data.size(); i += 5) {
                line += data[i];
                col = data[i] ? data[i + 1] : col + data[i + 1];
                if (data[i + 3] >= legend.size()) continue;
                auto kind = std::find(target.begin(), target.end(), legend[data[i + 3]]);
                if (kind == target.end()) continue;
                if (auto range = p->toOriginal({{line, col}, {line, col + data[i + 2]}});
                    range && range->start.line == range->end.line &&
                    range->end.character > range->start.character)
                    mapped.push_back({range->start.line, range->start.character,
                                      range->end.character - range->start.character,
                                      static_cast<U>(kind - target.begin())});
            }
            return encodeMappedTokens(std::move(mapped));
        } catch (...) {
            return {};
        }
    }
    bool translateEdit(Value& v, const Projection& p) {
        auto& edit = v.object();
        auto* r = edit.find("range");
        if (!r) return false;
        auto mapped = p.toOriginal(read<Range>(*r));
        if (!mapped) return false;
        *r = span(*mapped);
        return true;
    }
    bool completionItem(Value& v, const Projection& p) {
        auto& item = v.object();
        if (item.contains("command")) return false;
        if (auto* edit = item.find("textEdit"); edit && !translateEdit(*edit, p)) return false;
        if (auto* edits = item.find("additionalTextEdits"))
            for (auto& edit : edits->array())
                if (!translateEdit(edit, p)) return false;
        item.remove("data");
        return true;
    }
    Value request(std::string_view method, Value params) {
        try {
            auto& obj = params.object();
            auto& d = obj.get("textDocument").object();
            auto p = snapshot(DocumentUri::parse(d.get("uri").string()));
            if (!p) return nullptr;
            auto projected = p->toGenerated(read<Position>(obj.get("position")));
            if (!projected) return nullptr;
            d["uri"] = p->generatedUri.toString();
            obj["position"] = point(*projected);
            auto response = call(method, params);
            if (response.isNull()) return response;
            std::lock_guard lock(mutex);
            if (method == "textDocument/hover") {
                if (auto* r = response.object().find("range")) {
                    auto mapped = p->toOriginal(read<Range>(*r));
                    if (!mapped)
                        response.object().remove("range");
                    else
                        *r = span(*mapped);
                }
            } else if (method == "textDocument/completion") {
                if (response.isObject() && response.object().contains("itemDefaults")) return nullptr;
                auto& items = response.isArray() ? response.array() : response.object().get("items").array();
                std::erase_if(items, [&](auto& item) { return !completionItem(item, *p); });
            } else {
                auto location = [this](Value& v) {
                    auto loc = read<::lsp::Location>(v);
                    if (!mapLocation(loc)) return false;
                    v = Object{{"uri", loc.uri.toString()}, {"range", span(loc.range)}};
                    return true;
                };
                if (response.isArray())
                    std::erase_if(response.array(), [&](auto& v) { return !location(v); });
                else if (!location(response))
                    return nullptr;
            }
            return response;
        } catch (...) {
            return nullptr;
        }
    }
};
#endif
Backend::Backend(std::string e, std::string d, Publish p)
    : impl_(std::make_unique<Impl>(std::move(e), std::move(d), std::move(p))) {}
Backend::~Backend() = default;
bool Backend::start(const ::lsp::InitializeParams& p) {
    return impl_->start(p);
}
void Backend::stop() {
    impl_->stop();
}
bool Backend::active() const {
    return impl_->alive;
}
void Backend::sync(const DocumentUri& u, const tooling::DocumentSnapshot& s,
                   std::vector<::lsp::Diagnostic> d) {
    impl_->sync(u, s, std::move(d));
}
void Backend::close(const DocumentUri& u) {
    impl_->close(u);
}
std::vector<::lsp::Uint> Backend::tokens(const DocumentUri& u) {
    return impl_->tokens(u);
}
Value Backend::request(std::string_view m, Value p) {
    return impl_->request(m, std::move(p));
}
} // namespace lbx::lsp::cpp
