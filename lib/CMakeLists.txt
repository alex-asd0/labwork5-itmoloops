set(CMAKE_CXX_STANDARD 20)

add_subdirectory(effects)
add_subdirectory(instruments)
add_subdirectory(note)
add_subdirectory(parser)
add_subdirectory(pattern)

add_library(itmoloops_lib lib.cpp)
target_include_directories(itmoloops_lib PUBLIC .)


target_link_libraries(itmoloops_lib PRIVATE pattern)
target_link_libraries(itmoloops_lib PRIVATE parser)
