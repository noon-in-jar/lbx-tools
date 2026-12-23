cmake_minimum_required(VERSION 4.0)
project(LBXTools VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CTest)
option(LBX_TOOLS_BUILD_LSP "Build the native LBX language server" ON)

include(cmake/Dependencies.cmake)
add_subdirectory(libs/tooling)
if(LBX_TOOLS_BUILD_LSP)
    add_subdirectory(tools/lbx-lsp)
endif()
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

install(FILES LICENSE licenses/lbx.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/lbx-tools/licenses)
if(LBX_TOOLS_BUILD_LSP)
    install(FILES licenses/lsp-framework.txt licenses/lsp-framework-third-party.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/lbx-tools/licenses)
endif()
