#include "options.h"
#include "server.h"
#include "transport/stdio.h"
#include <cstdlib>
#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    try {
        const auto options = lbx::lsp::parseOptions(argc, argv);
        if (options.help) {
            std::cerr << lbx::lsp::usage << '\n';
            return EXIT_SUCCESS;
        }
        lbx::lsp::StdioStream stream;
        lbx::lsp::Server server(stream, options.profile);
        return server.run();
    } catch (const std::exception& e) {
        std::cerr << "lbx-lsp: " << e.what() << '\n';
        return EXIT_FAILURE;
    } catch (...) {
        std::cerr << "lbx-lsp: unexpected failure\n";
        return EXIT_FAILURE;
    }
}
