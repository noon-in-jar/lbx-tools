option(LBX_USE_INSTALLED "Use an installed LBX CMake package instead of the pinned source" OFF)
set(LBX_SOURCE_DIR "" CACHE PATH "Local LBX compiler source checkout (optional)")

function(lbx_tools_load_compiler)
    # The compiler registers a separate WASM test for its excluded CLI bindings.
    set(BUILD_TESTING OFF)
    if(LBX_SOURCE_DIR)
        add_subdirectory("${LBX_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/lbx-compiler" EXCLUDE_FROM_ALL)
    elseif(LBX_USE_INSTALLED)
        # Imported targets created by find_package must also be visible to the
        # sibling component directories that consume the compiler.
        find_package(LBX 0.1 CONFIG REQUIRED GLOBAL)
    else()
        FetchContent_Declare(lbx_compiler
            GIT_REPOSITORY https://github.com/noon-in-jar/lbx.git
            GIT_TAG 4c64ff2c229723eecfdd07295b647d7fae1fdf49fd5af08be72e223433b2597a
            EXCLUDE_FROM_ALL)
        FetchContent_MakeAvailable(lbx_compiler)
    endif()
endfunction()
