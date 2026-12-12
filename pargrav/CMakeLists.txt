add_executable(pargrav)
target_sources(pargrav PRIVATE
    src/main.cpp
    include/particle_system.hpp
    src/particle_system.cpp
)

target_include_directories(pargrav PRIVATE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_link_libraries(pargrav PRIVATE project_warnings GSL common)
