set(COMMON_SRC_FILES
  "${CMAKE_SOURCE_DIR}/pargrav/src/parallel_config.cpp"
  "${CMAKE_SOURCE_DIR}/pargrav/src/particle_system.cpp"
)

set(CURRENT_DIR_SRC_FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/test_parallel_config.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/test_particle_system.cpp"
)

add_unit_test_target(
  TARGET_NAME utpargrav
  SOURCE_FILES ${COMMON_SRC_FILES} ${CURRENT_DIR_SRC_FILES}
  LIBRARY_FILTER pargrav
  COVERAGE_DIR coverage-pargrav
  LIBRARY_TO_LINK common
  INCLUDE_DIRS "${CMAKE_SOURCE_DIR}/pargrav/include"
)
