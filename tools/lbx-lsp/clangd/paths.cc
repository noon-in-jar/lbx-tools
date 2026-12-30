#include "paths.h"
#include <lsp/json/json.h>
#include <fstream>
#include <algorithm>
#include <set>
#include <iostream>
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
// Compare paths using Windows' usual case-insensitive spelling. Preserve the
// actual database path for the URI sent to clangd rather than changing its case.
fs::path normalized(fs::path p) {
    p = p.lexically_normal();
    if (p.has_relative_path() && p.filename().empty()) p = p.parent_path();
    return p;
}
fs::path comparisonPath(const fs::path& p) {
#ifdef _WIN32
    auto s = p.generic_wstring();
    // Windows paths may differ in drive or directory casing in compiler and editor.
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) {
        return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c - L'A' + L'a') : c;
    });
    return normalized(fs::path(s));
#else
    return normalized(p);
#endif
}
bool samePath(const fs::path& a, const fs::path& b) {
    return comparisonPath(a) == comparisonPath(b);
}
std::optional<fs::path> relativeBeneath(const fs::path& child, const fs::path& parent) {
    const auto c = normalized(child), p = normalized(parent);
    auto r = comparisonPath(c).lexically_relative(comparisonPath(p));
    if (r.empty() || *r.begin() == ".." || r.is_absolute()) return std::nullopt;
    // Recover the original spelling of the relative components (not case-folded).
    fs::path result;
    auto it = c.begin();
    for (auto part = p.begin(); part != p.end() && it != c.end(); ++part) ++it;
    for (; it != c.end(); ++it) result /= *it;
    return result.empty() ? fs::path(".") : result;
}
bool isDb(const fs::path& p) {
    std::error_code ec;
    return fs::is_regular_file(p / "compile_commands.json", ec);
}
// Prefer a single nested Ninja build database when there is no conventional
// root/build database. Multiple configurations require explicit selection.
fs::path discoverDatabase(const fs::path& root) {
    if (isDb(root)) return root;
    if (isDb(root / "build")) return root / "build";
    std::error_code ec;
    std::vector<fs::path> candidates;
    fs::directory_iterator entries(root / "build", fs::directory_options::skip_permission_denied, ec);
    for (auto it = entries; !ec && it != fs::directory_iterator{}; it.increment(ec)) {
        if (isDb(it->path())) candidates.push_back(it->path());
    }
    if (candidates.size() == 1) return candidates.front();
    if (candidates.size() > 1)
        std::cerr << "lbx-lsp: multiple nested compile databases; set LBX_COMPILE_COMMANDS_DIR to select one\n";
    return {};
}
// CMake records the real project source root in the cache. Use it when present
// rather than assuming a copied compilation database's directory is the build.
std::optional<fs::path> cmakeSource(const fs::path& build) {
    std::ifstream cache(build / "CMakeCache.txt");
    std::string line;
    constexpr std::string_view prefix = "CMAKE_HOME_DIRECTORY:INTERNAL=";
    while (std::getline(cache, line)) {
        if (!line.starts_with(prefix)) continue;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        return path(std::string_view(line).substr(prefix.size())).lexically_normal();
    }
    return std::nullopt;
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
        return samePath(path(a.fsPath()), path(b.fsPath()));
    }
#elif defined(__APPLE__)
    // clangd can return /private/var for a projection opened under /var.
    if (localFile(a) && localFile(b)) {
        std::error_code ec;
        const auto left = fs::weakly_canonical(path(a.fsPath()), ec);
        if (ec) return false;
        const auto right = fs::weakly_canonical(path(b.fsPath()), ec);
        return !ec && left == right;
    }
#endif
    return false;
}
Paths::Paths(const ::lsp::Uri& root, const std::string& explicitDirectory) {
    try {
        if (localFile(root)) root_ = path(root.fsPath()).lexically_normal();
        if (!explicitDirectory.empty())
            database_ = fs::absolute(path(explicitDirectory)).lexically_normal();
        else if (!root_.empty()) database_ = discoverDatabase(root_);
        if (database_.empty() || !isDb(database_)) return;
        std::ifstream input(database_ / "compile_commands.json", std::ios::binary);
        auto data = ::lsp::json::parse(std::string(std::istreambuf_iterator<char>(input), {}));
        std::set<fs::path> files;
        for (const auto& item : data.array()) {
            const auto& obj = item.object();
            auto file = path(obj.get("file").string());
            auto commandDir = fs::absolute(path(obj.get("directory").string())).lexically_normal();
            if (file.is_relative()) file = commandDir / file;
            file = file.lexically_normal();
            if (utf8(file).ends_with(".lbx.cc")) files.insert(file);
            auto gen = generatedRoot(file);
            if (!gen || root_.empty()) continue;
            const auto buildParent = gen->parent_path().parent_path().parent_path();
            auto base = commandDir;
            auto sourceBase = root_;
            // Locate the actual CMake top-level build directory, including when
            // the database was copied into the source tree by CMake Tools.
            for (auto ancestor = buildParent; !ancestor.empty();) {
                if (auto cmake = cmakeSource(ancestor)) {
                    base = ancestor;
                    sourceBase = *cmake;
                    break;
                }
                auto parent = ancestor.parent_path();
                if (parent == ancestor) break;
                ancestor = std::move(parent);
            }
            auto relative = relativeBeneath(buildParent, base);
            if (!relative) continue;
            auto source = normalized(sourceBase / *relative);
            if (std::none_of(generatedRoots_.begin(), generatedRoots_.end(), [&](const GeneratedRoot& x) {
                    return samePath(x.generated, *gen) && samePath(x.source, source);
                })) generatedRoots_.push_back({*gen, std::move(source)});
        }
        compiled_.assign(files.begin(), files.end());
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
            auto relative = relativeBeneath(original, gen.source);
            if (!relative) continue;
            auto candidate = gen.generated / *relative;
            if (!header) candidate += ".cc";
            std::error_code ec;
            if (header) {
                if (fs::is_regular_file(candidate, ec)) matches.push_back(candidate);
            } else {
                auto compiled = std::find_if(compiled_.begin(), compiled_.end(), [&](const fs::path& file) {
                    return samePath(file, candidate);
                });
                if (compiled != compiled_.end()) matches.push_back(*compiled);
            }
        }
        if (matches.size() == 1) return fileUri(matches.front());
        // Never silently parse raw LBX headers in a known ambiguous generated
        // context. Keep the native LBX diagnostics and wait for an explicit build.
        if (matches.size() > 1) return {};
        // Virtual sibling preserves ordinary relative includes. No generated file is written.
        original += header ? ".hpp" : ".cc";
        return fileUri(original);
    } catch (...) {
        return {};
    }
}
} // namespace lbx::lsp::cpp
