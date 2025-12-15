add_library(
    parser
    parser.cpp
)

target_link_libraries(parser PRIVATE effects instruments note pattern)