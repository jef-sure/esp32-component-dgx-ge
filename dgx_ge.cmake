# For the engine cloned into the project's components/: its functions in the project's CMakeLists, after project.cmake and
# before project():
#     include(components/dgx-ge/dgx_ge.cmake)
#     dgx_ge_now_events(8)
# The others are for main/CMakeLists.txt, after its idf_component_register, wherever the engine is, and need no include
# there (project_include.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/project_include.cmake")
