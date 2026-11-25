# Shared configuration template for VKR and projects using its package.

# Compilation options
option(USE_CCACHE "Use ccache for compilation" ON)

if(NOT TARGET vkr::vkr)
  set(_window_backend_default "${VKR_PLATFORM_DEFAULT_WINDOW_BACKEND}")
  if(NOT DEFINED WINDOW_BACKEND AND DEFINED CACHE{VKR_WINDOW_BACKEND})
    set(_window_backend_default "$CACHE{VKR_WINDOW_BACKEND}")
  endif()
  set(WINDOW_BACKEND "${_window_backend_default}" CACHE STRING "Window and input backend")
  unset(_window_backend_default)
  set_property(CACHE WINDOW_BACKEND PROPERTY STRINGS GLFW SDL3)
  if(NOT WINDOW_BACKEND MATCHES "^(GLFW|SDL3)$")
    message(FATAL_ERROR "WINDOW_BACKEND must be GLFW or SDL3 (got '${WINDOW_BACKEND}')")
  endif()
  option(ENABLE_SLANG "Enable Slang shader compilation" ${VKR_PLATFORM_DEFAULT_SLANG})
  option(ENABLE_TOOLING "Build Vulkan diagnostic tools" ON)
endif()
