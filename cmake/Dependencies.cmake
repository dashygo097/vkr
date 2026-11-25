# Find and configure all external dependencies

# Vulkan SDK
find_package(Vulkan REQUIRED COMPONENTS ${VKR_PLATFORM_VULKAN_COMPONENTS})
vkr_configure_shaderc_headers(VKR_SHADERC_HEADERS_FOUND)
if(NOT VKR_SHADERC_HEADERS_FOUND)
  message(FATAL_ERROR "Shaderc headers are required for the Android build of VKR")
endif()

set(HAS_SLANG FALSE)
if(ENABLE_SLANG)
  get_filename_component(vulkan_library_dir "${Vulkan_LIBRARY}" DIRECTORY)
  find_package(slang CONFIG QUIET
    HINTS "${vulkan_library_dir}/cmake/slang"
  )
  if(TARGET slang::slang)
    set(HAS_SLANG TRUE)
    message(STATUS "Slang support enabled")
  else()
    message(STATUS "Slang support disabled: Slang package not found")
  endif()
endif()

if(VKR_USE_SYSTEM_SHADERC_DEPS)
  find_package(SPIRV-Tools CONFIG REQUIRED)
  find_package(SPIRV-Tools-opt CONFIG REQUIRED)
  find_package(glslang CONFIG REQUIRED)
endif()

# 3rdparty
if(WINDOW_BACKEND STREQUAL "GLFW")
  set(GLFW_BUILD_DOCS     OFF CACHE BOOL "Disable GLFW docs" FORCE)
  set(GLFW_BUILD_TESTS    OFF CACHE BOOL "Disable GLFW tests" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "Disable GLFW examples" FORCE)

  add_subdirectory(3rdparty/glfw EXCLUDE_FROM_ALL)
  set(VKR_WINDOW_LIBRARY glfw)
  set(VKR_IMGUI_PLATFORM_BACKEND imgui_impl_glfw)
  get_target_property(VKR_WINDOW_BACKEND_VERSION glfw VERSION)
elseif(WINDOW_BACKEND STREQUAL "SDL3")
  find_package(SDL3 CONFIG REQUIRED)
  vkr_configure_sdl3_headers()
  set(VKR_WINDOW_LIBRARY SDL3::SDL3)
  set(VKR_IMGUI_PLATFORM_BACKEND imgui_impl_sdl3)
  set(VKR_WINDOW_BACKEND_VERSION "${SDL3_VERSION}")
endif()
add_subdirectory(3rdparty/glm EXCLUDE_FROM_ALL)
add_subdirectory(3rdparty/tinyobjloader EXCLUDE_FROM_ALL)
add_subdirectory(3rdparty/spdlog EXCLUDE_FROM_ALL)
add_subdirectory(3rdparty/tomlplusplus EXCLUDE_FROM_ALL)
add_subdirectory(3rdparty/ImGuizmo EXCLUDE_FROM_ALL)

add_library(imgui STATIC
  3rdparty/imgui/imgui.cpp
  3rdparty/imgui/imgui_draw.cpp
  3rdparty/imgui/imgui_tables.cpp
  3rdparty/imgui/imgui_widgets.cpp
  3rdparty/imgui/imgui_demo.cpp
  3rdparty/imgui/backends/${VKR_IMGUI_PLATFORM_BACKEND}.cpp
  3rdparty/imgui/backends/imgui_impl_vulkan.cpp
)
target_include_directories(imgui PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/imgui>"
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/imgui/backends>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/vkr/thirdparty/imgui>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/vkr/thirdparty/imgui/backends>"
)
target_link_libraries(imgui PRIVATE ${VKR_WINDOW_LIBRARY} Vulkan::Vulkan)

add_library(ImGuiColorTextEdit STATIC 3rdparty/ImGuiColorTextEdit/TextEditor.cpp)
target_include_directories(ImGuiColorTextEdit PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/ImGuiColorTextEdit>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/vkr/thirdparty/ImGuiColorTextEdit>"
)
target_link_libraries(ImGuiColorTextEdit PUBLIC imgui)

add_library(stb INTERFACE)
target_include_directories(stb INTERFACE
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/stb>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/vkr/thirdparty/stb>"
)

set_property(TARGET imguizmo PROPERTY INTERFACE_INCLUDE_DIRECTORIES
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/ImGuizmo/src>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/vkr/thirdparty/ImGuizmo>"
)
target_include_directories(tomlplusplus_tomlplusplus INTERFACE
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)
target_link_libraries(imguizmo PUBLIC imgui)
