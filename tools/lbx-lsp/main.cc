#include "options.h"
#include "server.h"
#include "transport/stdio.h"
#include <cstdlib>
#include <csignal>
#include <exception>
#include <iostream>

int main(int argc, char** argv) {
#ifdef SIGPIPE
    std::signal(SIGPIPE, SIG_IGN); // optional clangd child can exit at any time
#endif
    try {
        const auto options = lbx::lsp::parseOptions(argc, argv);
        if (options.help) {
            std::cerr << lbx::lsp::usage << '\n';
            return EXIT_SUCCESS;
        }
        lbx::lsp::StdioStream stream;
        lbx::lsp::Server server(stream, options);
        return server.run();
    } catch (const std::exception& e) {
        std::cerr << "lbx-lsp: " << e.what() << '\n';
        return EXIT_FAILURE;
    } catch (...) {
        std::cerr << "lbx-lsp: unexpected failure\n";
        return EXIT_FAILURE;
    }
}
