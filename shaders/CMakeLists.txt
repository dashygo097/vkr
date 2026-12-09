foreach(shader IN ITEMS
    present.vert
    present.frag
    ui.vert
    ui.frag
)

  set(shader_file "${CMAKE_CURRENT_SOURCE_DIR}/${shader}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_file}")
  file(READ "${shader_file}" shader_source)
  string(MAKE_C_IDENTIFIER "${shader}" shader_symbol)

  file(CONFIGURE
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${shader}.hh"
    CONTENT [=[
#pragma once

namespace vulkgraph::shaders {

inline constexpr char @shader_symbol@[] = R"vulkgraph(@shader_source@)vulkgraph";

} // namespace vulkgraph::shaders
]=]
    @ONLY
  )
endforeach()

target_include_directories(vulkgraph PRIVATE "${PROJECT_BINARY_DIR}")
