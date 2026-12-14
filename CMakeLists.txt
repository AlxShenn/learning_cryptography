cmake_minimum_required(VERSION 3.16)
project(learningCryptography LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Sql Concurrent)

file(GLOB SOURCES CONFIGURE_DEPENDS src/*.cpp include/*.h)
add_executable(learningCryptography WIN32 MACOSX_BUNDLE ${SOURCES} resources/resources.qrc)
target_include_directories(learningCryptography PRIVATE include)
target_link_libraries(learningCryptography PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Sql Qt${QT_VERSION_MAJOR}::Concurrent)
