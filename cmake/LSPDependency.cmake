set(LSP_FRAMEWORK_SOURCE_DIR "" CACHE PATH "Local lsp-framework source checkout (optional)")

function(lbx_tools_load_lsp)
    # Scope these settings to the LSP dependency. Its upstream target has no
    # explicit STATIC/SHARED type; the server must carry the protocol library.
    set(BUILD_SHARED_LIBS OFF)
    # Upstream's CMake minimum predates CMP0077; have its option()s respect
    # these normal variables without forcing the parent's cache options.
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(LSP_BUILD_EXAMPLES OFF)
    set(LSP_BUILD_TESTS OFF)
    set(LSP_INSTALL OFF)
    if(LSP_FRAMEWORK_SOURCE_DIR)
        add_subdirectory("${LSP_FRAMEWORK_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/lsp-framework" EXCLUDE_FROM_ALL)
    else()
        FetchContent_Declare(lsp_framework
            GIT_REPOSITORY https://github.com/leon-bckl/lsp-framework.git
            GIT_TAG a4389dda08c8151446826b3c23e38f7e7d1407cc
            EXCLUDE_FROM_ALL)
        FetchContent_MakeAvailable(lsp_framework)
    endif()
endfunction()
