add_library(lbx-tooling STATIC src/analysis.cc src/document.cc)
add_library(lbx::tooling ALIAS lbx-tooling)
target_compile_features(lbx-tooling PUBLIC cxx_std_23)
target_link_libraries(lbx-tooling PUBLIC lbx::compiler)
set_target_properties(lbx-tooling PROPERTIES CXX_EXTENSIONS OFF)
target_sources(lbx-tooling PUBLIC FILE_SET HEADERS BASE_DIRS include FILES
    include/lbx/tooling/analysis.h include/lbx/tooling/document.h)
install(TARGETS lbx-tooling ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    FILE_SET HEADERS DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
