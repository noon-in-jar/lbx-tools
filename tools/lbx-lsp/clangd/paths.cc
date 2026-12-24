#include "paths.h"
#include <lsp/json/json.h>
#include <fstream>
#include <algorithm>
#include <set>
namespace lbx::lsp::cpp {
namespace fs = std::filesystem;
namespace {
fs::path path(std::string_view s) {
    auto u = std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size());
#ifdef _WIN32
    // VS Code commonly sends lower-case drive letters; compile_commands.json
    // often uses upper-case drive letters. Normalize before path comparisons.
    if (u.size() >= 2 && u[1] == u8':' && u[0] >= u8'a' && u[0] <= u8'z') u[0] -= 32;
#endif
    return fs::path(u);
}
std::string utf8(const fs::path& p) {
    auto s = p.generic_u8string();
    return {s.begin(), s.end()};
}
bool localFile(const ::lsp::Uri& u) {
    return u.isFileUri() && (!u.hasAuthority() || u.authority().empty() || u.authority() == "localhost") &&
           !u.hasQuery() && !u.hasFragment();
}
::lsp::Uri fileUri(const fs::path& p) {
    auto s = utf8(fs::absolute(p)); // generic path always uses forward slashes
#ifdef _WIN32
    if (!s.starts_with('/')) s.insert(0, 1, '/');
#endif
    ::lsp::Uri uri;
    uri.setScheme("file");
    uri.setAuthority({});
    uri.setPath(s);
    return uri;
}
bool beneath(const fs::path& child, const fs::path& parent) {
    auto r = child.lexically_relative(parent);
    return !r.empty() && *r.begin() != ".." && !r.is_absolute();
}
std::optional<fs::path> generatedRoot(const fs::path& p) {
    fs::path current;
    for (auto it = p.begin(); it != p.end(); ++it) {
        current /= *it;
        if (*it != "lbx") continue;
        auto candidate = current;
        auto next = std::next(it);
        if (next == p.end()) continue;
        candidate /= *next++;
        if (next == p.end()) continue;
        auto signature = utf8(*next);
        if (signature.size() != 16 || signature.find_first_not_of("0123456789abcdef") != std::string::npos)
            continue;
        return candidate / *next;
    }
    return std::nullopt;
}
} // namespace
bool sameGeneratedUri(const ::lsp::Uri& a, const ::lsp::Uri& b) {
    if (a == b) return true;
#ifdef _WIN32
    if (localFile(a) && localFile(b)) {
        return path(a.fsPath()).lexically_normal() == path(b.fsPath()).lexically_normal();
    }
#endif
    return false;
}
Paths::Paths(const ::lsp::Uri& root, const std::string& explicitDirectory) {
    try {
        if (localFile(root)) root_ = path(root.fsPath()).lexically_normal();
        auto isDb = [](const fs::path& p) {
            std::error_code ec;
            return fs::is_regular_file(p / "compile_commands.json", ec);
        };
        if (!explicitDirectory.empty())
            database_ = fs::absolute(path(explicitDirectory)).lexically_normal();
        else if (!root_.empty()) {
            if (isDb(root_))
                database_ = root_;
            else if (isDb(root_ / "build"))
                database_ = root_ / "build";
        }
        if (database_.empty() || !isDb(database_)) return;
        std::ifstream input(database_ / "compile_commands.json", std::ios::binary);
        auto data = ::lsp::json::parse(std::string(std::istreambuf_iterator<char>(input), {}));
        std::set<fs::path> roots, files;
        for (const auto& item : data.array()) {
            const auto& obj = item.object();
            auto file = path(obj.get("file").string());
            if (file.is_relative()) file = path(obj.get("directory").string()) / file;
            file = file.lexically_normal();
            if (utf8(file).ends_with(".lbx.cc")) files.insert(file);
            if (auto gen = generatedRoot(file)) roots.insert(*gen);
        }
        compiled_.assign(files.begin(), files.end());
        generatedRoots_.assign(roots.begin(), roots.end());
    } catch (...) {
        compiled_.clear();
        generatedRoots_.clear();
    }
}
::lsp::Uri Paths::shadow(const ::lsp::Uri& source) const {
    if (!localFile(source)) return {};
    try {
        auto original = path(source.fsPath()).lexically_normal();
        bool header = original.extension() == ".lbxh";
        if (!header && original.extension() != ".lbx") return {};
        // lbx_add_sources mirrors each calling CMake source directory under its corresponding build
        // directory.
        std::vector<fs::path> matches;
        for (const auto& gen : generatedRoots_) {
            if (root_.empty() || !beneath(gen, database_)) continue;
            auto buildParent = gen.parent_path().parent_path().parent_path();
            auto sourceParent = (root_ / buildParent.lexically_relative(database_)).lexically_normal();
            if (!beneath(original, sourceParent)) continue;
            auto candidate = gen / original.lexically_relative(sourceParent);
            if (!header) candidate += ".cc";
            std::error_code ec;
            if (header ? fs::is_regular_file(candidate, ec)
                       : std::binary_search(compiled_.begin(), compiled_.end(), candidate))
                matches.push_back(candidate);
        }
        if (matches.size() == 1) return fileUri(matches.front());
        // Virtual sibling preserves ordinary relative includes. No generated file is written.
        original += header ? ".hpp" : ".cc";
        return fileUri(original);
    } catch (...) {
        return {};
    }
}
} // namespace lbx::lsp::cpp
