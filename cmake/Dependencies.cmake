# Find and configure all external dependencies

set(vkr_build_shared_libs "${BUILD_SHARED_LIBS}")
set(BUILD_SHARED_LIBS OFF)

add_subdirectory(3rdparty/Vulkan-Headers EXCLUDE_FROM_ALL)
find_package(Vulkan REQUIRED COMPONENTS ${VKR_PLATFORM_VULKAN_COMPONENTS})

set(SHADERC_GLSLANG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/glslang")
set(SHADERC_SPIRV_HEADERS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/SPIRV-Headers")
set(SHADERC_SPIRV_TOOLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/SPIRV-Tools")
set(SHADERC_SKIP_TESTS ON)
set(SHADERC_SKIP_EXAMPLES ON)
set(SHADERC_SKIP_EXECUTABLES ON)
set(SHADERC_SKIP_COPYRIGHT_CHECK ON)
set(SPIRV_SKIP_EXECUTABLES ON)
set(SHADERC_ENABLE_SHARED_CRT ON)
add_subdirectory(3rdparty/shaderc EXCLUDE_FROM_ALL)
find_package(Threads REQUIRED)
target_link_libraries(shaderc_combined INTERFACE Threads::Threads)
target_include_directories(shaderc_combined SYSTEM INTERFACE
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/shaderc/libshaderc/include>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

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

if(WINDOW_BACKEND STREQUAL "GLFW")
  set(GLFW_BUILD_DOCS     OFF CACHE BOOL "Disable GLFW docs" FORCE)
  set(GLFW_BUILD_TESTS    OFF CACHE BOOL "Disable GLFW tests" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "Disable GLFW examples" FORCE)

  add_subdirectory(3rdparty/glfw EXCLUDE_FROM_ALL)
  set(VKR_WINDOW_LIBRARY glfw)
  set(VKR_IMGUI_PLATFORM_BACKEND imgui_impl_glfw)
  get_target_property(VKR_WINDOW_BACKEND_VERSION glfw VERSION)
elseif(WINDOW_BACKEND STREQUAL "SDL3")
  set(SDL_INSTALL ON)
  set(SDL_TEST_LIBRARY OFF)
  set(SDL_TESTS OFF)
  set(SDL_EXAMPLES OFF)
  if(ANDROID AND NOT CMAKE_CROSSCOMPILING)
    set(SDL_OPENGLES OFF)
  endif()
  if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.25")
    add_subdirectory(3rdparty/sdl3 SYSTEM)
  else()
    add_subdirectory(3rdparty/sdl3)
  endif()
  set(VKR_WINDOW_LIBRARY SDL3::SDL3)
  set(VKR_IMGUI_PLATFORM_BACKEND imgui_impl_sdl3)
  get_directory_property(VKR_WINDOW_BACKEND_VERSION DIRECTORY 3rdparty/sdl3
    DEFINITION SDL3_VERSION)
elseif(WINDOW_BACKEND STREQUAL "ANDROID")
  set(VKR_WINDOW_LIBRARY android)
  set(VKR_IMGUI_PLATFORM_BACKEND imgui_impl_android)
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
set_target_properties(imgui PROPERTIES
  ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/3rdparty/imgui"
)
target_include_directories(imgui PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/imgui>"
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/imgui/backends>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/vkr/thirdparty/imgui>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/vkr/thirdparty/imgui/backends>"
)
target_link_libraries(imgui PRIVATE ${VKR_WINDOW_LIBRARY} Vulkan::Vulkan)

add_library(ImGuiColorTextEdit STATIC 3rdparty/ImGuiColorTextEdit/TextEditor.cpp)
set_target_properties(ImGuiColorTextEdit PROPERTIES
  ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/3rdparty/ImGuiColorTextEdit"
)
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

set(BUILD_SHARED_LIBS "${vkr_build_shared_libs}")
unset(vkr_build_shared_libs)
