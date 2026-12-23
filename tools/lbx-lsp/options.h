#pragma once

#include <lbx/profile.h>
#include <string_view>

namespace lbx::lsp {

struct Options {
    Profile profile = Profile::core;
    bool help = false;
};

inline constexpr std::string_view usage = "Usage: lbx-lsp [--profile core|ladybyte]";
Options parseOptions(int argc, char** argv);

} // namespace lbx::lsp
