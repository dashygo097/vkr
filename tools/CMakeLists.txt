set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

foreach(tool IN ITEMS list_extensions list_validation_layers check_physical_devices
                      check_device_extensions check_queue_families
                      check_memory_heaps check_features check_limits)
  add_executable(${tool} ${tool}.cpp)
  target_link_libraries(${tool} PRIVATE Vulkan::Vulkan)
endforeach()

vkr_add_platform_app(check_surface_support "${WINDOW_BACKEND}" check_surface_support.cpp)
target_compile_definitions(check_surface_support PRIVATE VKR_WINDOW_BACKEND_${WINDOW_BACKEND}=1)
target_link_libraries(check_surface_support PRIVATE Vulkan::Vulkan ${VKR_WINDOW_LIBRARY})

file(GLOB_RECURSE SOURCE_FILES *.c *.cc *.cpp)

# stastics
make_paths_relative(REL_SOURCE_FILES SOURCE_FILES)
print_info("  -- Tools : ${REL_SOURCE_FILES}\n" "93")
