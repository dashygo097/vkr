# stastics

print_info("  ✓ Vulkan: ${Vulkan_INCLUDE_DIRS}\n" "90")

if(TARGET Vulkan::MoltenVK)
  print_info("  ✓ MoltenVK: ${Vulkan_MoltenVK_LIBRARY}\n" "90")
endif()

print_info("  ✓ ${WINDOW_BACKEND}: ${VKR_WINDOW_BACKEND_VERSION}\n" "90")

make_paths_relative(REL_HEADER_FILES VKR_HEADERS)
make_paths_relative(REL_SOURCE_FILES VKR_SOURCES)

make_preview_string(REL_HEADER_FILES 3)
print_info("  -- Header files: ${PREVIOUS_SCOPE_VAR}\n" "94")
make_preview_string(REL_SOURCE_FILES 3)
print_info("  -- Source files: ${PREVIOUS_SCOPE_VAR}\n" "96")
