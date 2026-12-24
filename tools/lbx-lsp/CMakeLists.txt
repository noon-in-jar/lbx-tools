find_package(Threads REQUIRED GLOBAL)
add_library(lbx-lsp-core STATIC server.cc documents.cc capabilities.cc options.cc
    clangd/backend.cc clangd/projection.cc clangd/paths.cc
    protocol/diagnostics.cc protocol/positions.cc transport/stdio.cc features/semantic_tokens.cc)
target_compile_features(lbx-lsp-core PUBLIC cxx_std_23)
target_include_directories(lbx-lsp-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lbx-lsp-core PRIVATE LBX_TOOLS_VERSION="${PROJECT_VERSION}")
target_link_libraries(lbx-lsp-core PUBLIC lbx::tooling lsp Threads::Threads)
add_executable(lbx-lsp main.cc)
target_link_libraries(lbx-lsp PRIVATE lbx-lsp-core)
set_target_properties(lbx-lsp lbx-lsp-core PROPERTIES CXX_EXTENSIONS OFF)
# Preserve the original build-directory executable location for editor configs.
set_target_properties(lbx-lsp PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
install(TARGETS lbx-lsp RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
