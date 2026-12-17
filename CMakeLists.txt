# Builds LogicElements IDE on Linux. On Windows, use LogicElementsIDE.sln.
#
#   cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<Qt>/6.9.0/gcc_64
#   cmake --build build
cmake_minimum_required(VERSION 3.21)
project(LogicElementsIDE LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON) # LogicElements links its runtime into a shared library

find_package(Qt6 6.9 REQUIRED COMPONENTS Core Gui OpenGLWidgets SerialPort Svg Widgets)

# The compiler, the runtime, and the command line tool come from the repository next to this one
set(LOGICELEMENTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../LogicElements" CACHE PATH "Folder of the LogicElements repository")
if(NOT EXISTS "${LOGICELEMENTS_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "LogicElements isn't in ${LOGICELEMENTS_DIR}. Clone it there, or set LOGICELEMENTS_DIR.")
endif()
add_subdirectory("${LOGICELEMENTS_DIR}" LogicElements EXCLUDE_FROM_ALL)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

file(GLOB_RECURSE IDE_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(FILTER IDE_SOURCES EXCLUDE REGEX "/traits/ValueEditable") # unused, and not in LogicElementsIDE.sln either
file(GLOB IDE_MAIN_SOURCES CONFIGURE_DEPENDS main.cpp LogicElementsIDE*.cpp LogicElementsIDE*.h LogicElementsIDE.ui LogicElementsIDE.qrc)

add_executable(LogicElements-IDE ${IDE_MAIN_SOURCES} ${IDE_SOURCES})
target_precompile_headers(LogicElements-IDE PRIVATE stdafx.h)
target_include_directories(LogicElements-IDE PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${LOGICELEMENTS_DIR}/src/compiler/include"
    "${LOGICELEMENTS_DIR}/src/runtime/include"
    "${LOGICELEMENTS_DIR}/src/cli/comms/include")
target_link_libraries(LogicElements-IDE PRIVATE
    le_compiler_static le_host_comms LogicElements
    Qt6::Core Qt6::Gui Qt6::OpenGLWidgets Qt6::SerialPort Qt6::Svg Qt6::Widgets)

# The IDE starts the command line tool to simulate and upload, and looks for it next to itself first
add_custom_command(TARGET LogicElements-IDE POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:le> $<TARGET_FILE_DIR:LogicElements-IDE>)
add_dependencies(LogicElements-IDE le)
