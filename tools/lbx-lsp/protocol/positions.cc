#include "positions.h"
#include <algorithm>
#include <stdexcept>

namespace lbx::lsp {
namespace {
::lsp::Uint checkedUint(std::size_t n) {
    // LSP uinteger is restricted to [0, 2^31-1].
    if (n > 0x7fffffffu) throw std::out_of_range("LSP coordinate exceeds uinteger");
    return static_cast<::lsp::Uint>(n);
}

} // namespace

::lsp::Position position(const ::lbx::SourceFile& source, std::size_t byte) {
    // Compiler error spans may end inside a scalar; use its first byte instead.
    const auto& text = source.text();
    byte = std::min(byte, text.size());
    while (byte < text.size() && byte && (static_cast<unsigned char>(text[byte]) & 0xc0) == 0x80) --byte;
    auto p = source.utf16(byte);
    return {checkedUint(p.line), checkedUint(p.character)};
}

::lsp::Range range(const ::lbx::SourceFile& source, ::lbx::Range r) {
    return {position(source, r.begin.offset), position(source, r.end.offset)};
}

} // namespace lbx::lsp
