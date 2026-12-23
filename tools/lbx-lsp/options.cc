#include "options.h"
#include <stdexcept>
#include <string>

namespace lbx::lsp {

Options parseOptions(int argc, char** argv) {
    Options options;
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        options.help = true;
    } else if (argc == 3 && std::string_view(argv[1]) == "--profile") {
        const auto arg = std::string_view(argv[2]);
        if (arg == "ladybyte") options.profile = Profile::ladybyte;
        else if (arg != "core") throw std::invalid_argument("unknown LBX profile");
    } else if (argc != 1) {
        throw std::invalid_argument(std::string(usage));
    }
    return options;
}

} // namespace lbx::lsp
