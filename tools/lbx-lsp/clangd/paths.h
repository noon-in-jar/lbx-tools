#pragma once
#include <filesystem>
#include <vector>
#include <lsp/uri.h>
namespace lbx::lsp::cpp {
bool sameGeneratedUri(const ::lsp::Uri& a, const ::lsp::Uri& b);

class Paths {
  public:
    Paths(const ::lsp::Uri& root, const std::string& explicitDirectory);
    const std::filesystem::path& databaseDirectory() const {
        return database_;
    }
    ::lsp::Uri shadow(const ::lsp::Uri& source) const;

  private:
    std::filesystem::path root_, database_;
    struct GeneratedRoot {
        std::filesystem::path generated, source;
    };
    std::vector<std::filesystem::path> compiled_;
    std::vector<GeneratedRoot> generatedRoots_;
};
} // namespace lbx::lsp::cpp
