add_library(
    instruments
    instruments.cpp
)

target_link_libraries(instruments PRIVATE effects)