#pragma once

#include <lbx/profile.h>
#include <string_view>
#include <string>

namespace lbx::lsp {

struct Options {
    Profile profile = Profile::core;
    bool help = false;
    std::string clangd = "clangd";
    std::string compileCommandsDirectory;
};

inline constexpr std::string_view usage =
    "Usage: lbx-lsp [--profile core|ladybyte] [--clangd PATH | --no-clangd] [--compile-commands-dir DIR]";
Options parseOptions(int argc, char** argv);

} // namespace lbx::lsp
