add_library(android_triangle SHARED src/main/cpp/main.cpp)
target_link_libraries(android_triangle PRIVATE vkr::vkr)
