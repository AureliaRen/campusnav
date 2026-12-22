# 图模块独立测试：纯 C++，不依赖 Qt（课程要求算法可在无界面环境下验证）
add_executable(test_graph
    test_graph.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/graph/Graph.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/graph/Dijkstra.cpp)

target_include_directories(test_graph PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/graph)

target_compile_options(test_graph PRIVATE -Wall -Wextra)

add_test(NAME graph_unit_tests COMMAND test_graph)
