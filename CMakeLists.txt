# Builds LogicElements IDE on Linux and on Windows, together with LogicElements. The releases are built with it.
# On Windows, LogicElementsIDE.sln works too.
#
#   Linux:    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<Qt>/6.9.0/gcc_64
#             cmake --build build
#   Windows:  cmake -B build/cmake -DCMAKE_PREFIX_PATH=<Qt>/6.9.0/msvc2022_64
#             cmake --build build/cmake --config Release --target LogicElements-IDE --parallel
cmake_minimum_required(VERSION 3.21)
file(STRINGS src/Version.h IDE_VERSION REGEX "IDE_VERSION \"")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" IDE_VERSION "${IDE_VERSION}")
project(LogicElementsIDE VERSION ${IDE_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON) # LogicElements links its runtime into a shared library

# The libraries that packaging/qt.py puts into its static Qt for Linux
foreach(part CURSOR ICCCM IMAGE KEYSYMS RENDERUTIL)
    set(USE_XCB_${part}_STATIC ON)
endforeach()
find_library(XCB_RENDERUTIL_LIBRARY NAMES libxcb-render-util.a) # Qt looks for the shared one in spite of that
set(OpenGL_GL_PREFERENCE LEGACY)
find_package(Qt6 6.9 REQUIRED COMPONENTS Core Gui OpenGLWidgets SerialPort Svg Widgets)

# With the static Qt of packaging/qt.py, each program is a single file. The releases are built that way.
get_target_property(QT_TYPE Qt6::Core TYPE)
if(QT_TYPE STREQUAL STATIC_LIBRARY)
    set(STATIC_BUILD ON)
    set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
endif()

# The compiler, the runtime, and the command line tool come from the repository next to this one
set(LOGICELEMENTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../LogicElements" CACHE PATH "Folder of the LogicElements repository")
if(NOT EXISTS "${LOGICELEMENTS_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "LogicElements isn't in ${LOGICELEMENTS_DIR}. Clone it there, or set LOGICELEMENTS_DIR.")
endif()
add_subdirectory("${LOGICELEMENTS_DIR}" LogicElements EXCLUDE_FROM_ALL)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# The .vcxproj files list the same files. After adding or deleting one, run packaging/project_files.py.
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS src/test/*.cpp src/test/*.h)
list(REMOVE_ITEM CORE_SOURCES ${TEST_SOURCES})
file(GLOB IDE_MAIN_SOURCES CONFIGURE_DEPENDS main.cpp LogicElementsIDE*.cpp LogicElementsIDE*.h LogicElementsIDE.ui LogicElementsIDE*.qrc)

# Everything that both programs can use. It is compiled once, and each takes what it needs.
add_library(LogicElementsCore STATIC ${CORE_SOURCES})
target_include_directories(LogicElementsCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${LOGICELEMENTS_DIR}/src/compiler/include"
    "${LOGICELEMENTS_DIR}/src/runtime/include"
    "${LOGICELEMENTS_DIR}/src/cli/comms/include")
target_link_libraries(LogicElementsCore PUBLIC
    LogicElementsSim le_host_comms # the runtime of the simulator first: it has the memory of a large board
    Qt6::Core Qt6::Gui Qt6::OpenGLWidgets Qt6::SerialPort Qt6::Svg Qt6::Widgets)

# The program with the window. The tests are in it, and not in the library, because nothing calls them by name.
add_executable(LogicElements-IDE ${IDE_MAIN_SOURCES} ${TEST_SOURCES})
# The commands for scripts, and for AI agents
add_executable(LogicElements-CLI LogicElementsCLI.cpp)

# The compiler is a library of its own, so that a newer one can take its place. This one is inside the programs.
set(COMPILER_FILE "${CMAKE_CURRENT_BINARY_DIR}/compiler/${CMAKE_SHARED_LIBRARY_PREFIX}le_compiler${CMAKE_SHARED_LIBRARY_SUFFIX}")
add_custom_command(OUTPUT "${COMPILER_FILE}" DEPENDS le_compiler
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:le_compiler>" "${COMPILER_FILE}")
add_custom_target(CompilerFile DEPENDS "${COMPILER_FILE}")
if(STATIC_BUILD AND UNIX)
    target_link_options(le_compiler PRIVATE -static-libstdc++ -static-libgcc)
endif()

foreach(program LogicElements-IDE LogicElements-CLI)
    target_link_libraries(${program} PRIVATE LogicElementsCore)
    qt_add_resources(${program} compiler_in_${program} PREFIX /compiler BASE "${CMAKE_CURRENT_BINARY_DIR}/compiler" FILES "${COMPILER_FILE}")
    add_dependencies(${program} CompilerFile)
endforeach()
foreach(target LogicElementsCore LogicElements-IDE LogicElements-CLI)
    target_precompile_headers(${target} PRIVATE stdafx.h)
    if(MSVC)
        target_compile_options(${target} PRIVATE /bigobj /MP)
    endif()
endforeach()
if(WIN32)
    target_sources(LogicElements-IDE PRIVATE LogicElementsIDE.rc)
    target_sources(LogicElements-CLI PRIVATE LogicElementsCLI.rc)
    set_target_properties(LogicElements-IDE PROPERTIES WIN32_EXECUTABLE ON) # no console window
endif()
if(STATIC_BUILD AND UNIX)
    target_link_options(LogicElements-IDE PRIVATE -static-libstdc++ -static-libgcc)
    target_link_options(LogicElements-CLI PRIVATE -static-libstdc++ -static-libgcc)
    if(TARGET XCB::IMAGE) # as a static library, it doesn't say that it needs this one
        set_property(TARGET XCB::IMAGE APPEND PROPERTY INTERFACE_LINK_LIBRARIES -l:libxcb-util.a)
    endif()
    # The command line needs no display, and so does the program for its tests
    qt_import_plugins(LogicElements-IDE INCLUDE Qt6::QOffscreenIntegrationPlugin)
    qt_import_plugins(LogicElements-CLI INCLUDE_BY_TYPE platforms Qt6::QOffscreenIntegrationPlugin)
endif()
add_dependencies(LogicElements-IDE LogicElements-CLI) # the self-tests start it
