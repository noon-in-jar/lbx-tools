#include "options.h"
#include <stdexcept>
#include <cstdlib>
#include <string>

namespace lbx::lsp {

Options parseOptions(int argc, char** argv) {
    Options options;
    if (const auto* value = std::getenv("LBX_CLANGD_PATH")) options.clangd = value;
    if (const auto* value = std::getenv("LBX_COMPILE_COMMANDS_DIR")) options.compileCommandsDirectory = value;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--help" && argc == 2)
            options.help = true;
        else if (arg == "--profile" && i + 1 < argc) {
            std::string_view profile = argv[++i];
            if (profile == "ladybyte")
                options.profile = Profile::ladybyte;
            else if (profile == "core")
                options.profile = Profile::core;
            else
                throw std::invalid_argument("unknown LBX profile");
        } else if (arg == "--clangd" && i + 1 < argc)
            options.clangd = argv[++i];
        else if (arg == "--no-clangd")
            options.clangd.clear();
        else if (arg == "--compile-commands-dir" && i + 1 < argc)
            options.compileCommandsDirectory = argv[++i];
        else
            throw std::invalid_argument(std::string(usage));
    }
    return options;
}

} // namespace lbx::lsp
