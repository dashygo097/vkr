add_library(android_triangle SHARED main.cpp)
target_link_libraries(android_triangle PRIVATE vkr::vkr)
