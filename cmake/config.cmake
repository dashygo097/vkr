# VulkGraph build options
option(BUILD_SHARED_LIBS "Build as a shared library" ON)
option(USE_CCACHE "Use ccache for compilation" ON)

option(ENABLE_SLANG "Enable Slang shader compilation" ON)
option(ENABLE_TOOLING "Build Vulkan diagnostic tools" ON)
option(ENABLE_SAMPLES "Build VulkGraph samples" ON)

set(WINDOW_BACKEND SDL3 CACHE STRING "Window backend (GLFW, SDL3 or ANDROID)")
set_property(CACHE WINDOW_BACKEND PROPERTY STRINGS GLFW SDL3 ANDROID)
