#include "projection.h"
#include "protocol/positions.h"
namespace lbx::lsp::cpp {
namespace {
bool native(const Mapping& m) {
    return m.kind == MappingKind::cpp || m.kind == MappingKind::expression;
}
bool exact(const Mapping& m) {
    return m.original && m.original->end - m.original->begin == m.generated.end - m.generated.begin;
}
std::size_t offset(const SourceFile& s, ::lsp::Position p) {
    return s.offset({p.line, p.character});
}
} // namespace
std::optional<Projection> Projection::create(const ::lsp::DocumentUri& original,
                                             const ::lsp::DocumentUri& generated, int version,
                                             const tooling::DocumentSnapshot& snapshot) {
    // The generator requires a strict AST. Never analyse a stale/invalid projection.
    if (!generated.isValid() || !snapshot.analysis().completeSource ||
        !snapshot.analysis().syntax.diagnostics.empty())
        return std::nullopt;
    try {
        auto translated = generateMapped(snapshot.analysis().syntax.unit, {.lineDirectives = false});
        return Projection{original,
                          generated,
                          version,
                          static_cast<int>(snapshot.version()),
                          snapshot.analysis().source,
                          SourceFile(generated.toString(), std::move(translated.code)),
                          std::move(translated.map)};
    } catch (...) {
        return std::nullopt;
    }
}
std::optional<::lsp::Position> Projection::toGenerated(::lsp::Position p) const {
    try {
        const auto byte = offset(original, p);
        const Mapping* boundary = nullptr;
        for (const auto& m : map.segments) {
            if (!native(m) || !exact(m)) continue;
            if (m.original->begin <= byte && byte < m.original->end)
                return position(generated, m.generated.begin + byte - m.original->begin);
            if (byte == m.original->end) boundary = &m;
        }
        if (boundary) return position(generated, boundary->generated.end);
    } catch (...) {
    }
    return std::nullopt;
}
std::optional<::lsp::Range> Projection::toOriginal(::lsp::Range input, bool nativeOnly) const {
    try {
        auto begin = offset(generated, input.start), end = offset(generated, input.end);
        if (end < begin) return std::nullopt;
        for (const auto& m : map.segments) {
            if (!exact(m) || (nativeOnly && !native(m)) || begin < m.generated.begin || end > m.generated.end)
                continue;
            if (begin == end && begin == m.generated.end &&
                (end != generated.text().size() || m.original->end != original.text().size()))
                continue;
            auto o = m.original->begin + begin - m.generated.begin;
            return ::lsp::Range{position(original, o), position(original, o + end - begin)};
        }
    } catch (...) {
    }
    return std::nullopt;
}
} // namespace lbx::lsp::cpp
