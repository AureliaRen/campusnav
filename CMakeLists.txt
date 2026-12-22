cmake_minimum_required(VERSION 3.22)

project(CampusNav
    VERSION 1.0.0
    DESCRIPTION "校园导航与路线规划系统（C++/Qt6/MySQL）"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)   # Qt 元对象编译（信号槽需要）

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Sql Network)

qt_standard_project_setup()

set(APP_SOURCES
    src/main.cpp
    src/graph/Graph.h
    src/graph/Graph.cpp
    src/graph/Dijkstra.h
    src/graph/Dijkstra.cpp
    src/model/Place.h
    src/model/Road.h
    src/model/MapData.h
    src/repository/Database.h
    src/repository/Database.cpp
    src/repository/PlaceRepository.h
    src/repository/PlaceRepository.cpp
    src/repository/RoadRepository.h
    src/repository/RoadRepository.cpp
    src/repository/PathNetRepository.h
    src/repository/PathNetRepository.cpp
    src/repository/AccountRepository.h
    src/repository/AccountRepository.cpp
    src/service/AuthService.h
    src/service/AuthService.cpp
    src/service/MapService.h
    src/service/MapService.cpp
    src/util/Config.h
    src/util/Config.cpp
    src/util/PasswordHasher.h
    src/util/PasswordHasher.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/MapPage.h
    src/ui/MapPage.cpp
    src/ui/MapView.h
    src/ui/MapView.cpp
    src/ui/LoginDialog.h
    src/ui/LoginDialog.cpp
    src/ui/PlaceManagerPage.h
    src/ui/PlaceManagerPage.cpp
    src/ui/RoadManagerPage.h
    src/ui/RoadManagerPage.cpp
    src/ui/PlaceDialog.h
    src/ui/PlaceDialog.cpp
    src/ui/PlacePickerDialog.h
    src/ui/PlacePickerDialog.cpp
    src/ui/RoadDialog.h
    src/ui/RoadDialog.cpp
)

qt_add_executable(CampusNav WIN32 ${APP_SOURCES})

target_include_directories(CampusNav PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

qt_add_resources(CampusNav "app_res"
    PREFIX "/"
    FILES resources/style.qss
          resources/icon.png)

target_link_libraries(CampusNav PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Sql
    Qt6::Network)

install(TARGETS CampusNav RUNTIME DESTINATION .)

# 图算法独立测试（不依赖 Qt，可在无界面环境运行）
enable_testing()
add_subdirectory(tests)
