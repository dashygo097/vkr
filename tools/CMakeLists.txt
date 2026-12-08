set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_executable(list_extensions list_extensions.cpp)
target_link_libraries(list_extensions PRIVATE Vulkan::Vulkan)

add_executable(list_validation_layers list_validation_layers.cpp)
target_link_libraries(list_validation_layers PRIVATE Vulkan::Vulkan)

add_executable(check_physical_devices check_physical_devices.cpp)
target_link_libraries(check_physical_devices PRIVATE Vulkan::Vulkan)

add_executable(check_device_extensions check_device_extensions.cpp)
target_link_libraries(check_device_extensions PRIVATE Vulkan::Vulkan)

add_executable(check_queue_families check_queue_families.cpp)
target_link_libraries(check_queue_families PRIVATE Vulkan::Vulkan)

add_executable(check_memory_heaps check_memory_heaps.cpp)
target_link_libraries(check_memory_heaps PRIVATE Vulkan::Vulkan)

add_executable(check_features check_features.cpp)
target_link_libraries(check_features PRIVATE Vulkan::Vulkan)

add_executable(check_limits check_limits.cpp)
target_link_libraries(check_limits PRIVATE Vulkan::Vulkan)

if(WINDOW_BACKEND STREQUAL "ANDROID" OR
   (ANDROID AND CMAKE_CROSSCOMPILING AND WINDOW_BACKEND STREQUAL "SDL3"))
  add_library(check_surface_support SHARED check_surface_support.cpp)
else()
  add_executable(check_surface_support check_surface_support.cpp)
  if(WINDOW_BACKEND STREQUAL "SDL3")
    target_compile_definitions(check_surface_support PRIVATE SDL_MAIN_HANDLED)
  endif()
endif()

target_compile_definitions(check_surface_support PRIVATE VULKGRAPH_WINDOW_BACKEND_${WINDOW_BACKEND}=1)

target_link_libraries(check_surface_support PRIVATE Vulkan::Headers Vulkan::Vulkan ${VULKGRAPH_WINDOW_LIBRARY})

file(GLOB_RECURSE SOURCE_FILES *.c *.cc *.cpp)

# stastics
make_paths_relative(REL_SOURCE_FILES SOURCE_FILES)
print_info("  -- Tools : ${REL_SOURCE_FILES}\n" "93")
