add_library(android_triangle SHARED app/src/main/cpp/main.cpp)
target_link_libraries(android_triangle PRIVATE vulkgraph::vulkgraph)
