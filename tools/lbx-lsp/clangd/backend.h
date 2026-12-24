#pragma once
#include "projection.h"
#include <functional>
#include <memory>
namespace lbx::lsp::cpp {
class Backend {
  public:
    using Publish = std::function<void(::lsp::PublishDiagnosticsParams)>;
    Backend(std::string executable, std::string compilationDirectory, Publish publish);
    ~Backend();
    bool start(const ::lsp::InitializeParams&);
    void stop();
    bool active() const;
    void sync(const ::lsp::DocumentUri&, const tooling::DocumentSnapshot&, std::vector<::lsp::Diagnostic>);
    void close(const ::lsp::DocumentUri&);
    std::vector<::lsp::Uint> tokens(const ::lsp::DocumentUri&);
    ::lsp::json::Value request(std::string_view method, ::lsp::json::Value params);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace lbx::lsp::cpp
