option(LBX_USE_INSTALLED "Use an installed LBX CMake package instead of the pinned source" OFF)
set(LBX_SOURCE_DIR "" CACHE PATH "Local LBX compiler source checkout (optional)")

function(lbx_tools_load_compiler)
    if(LBX_SOURCE_DIR)
        add_subdirectory("${LBX_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/lbx-compiler" EXCLUDE_FROM_ALL)
    elseif(LBX_USE_INSTALLED)
        # Imported targets created by find_package must also be visible to the
        # sibling component directories that consume the compiler.
        find_package(LBX 0.1 CONFIG REQUIRED GLOBAL)
    else()
        FetchContent_Declare(lbx_compiler
            GIT_REPOSITORY https://github.com/noon-in-jar/lbx.git
            GIT_TAG aef3184e630ba456b8d36e1db3acbe5cec6c2d97c9aed37678b09c6e5d1f2d40
            EXCLUDE_FROM_ALL)
        FetchContent_MakeAvailable(lbx_compiler)
    endif()
endfunction()
