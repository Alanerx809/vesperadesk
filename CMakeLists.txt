cmake_minimum_required(VERSION 3.20)
project(VesperaDesk LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(
    sqlite3_amalgamation
    URL https://www.sqlite.org/2024/sqlite-amalgamation-3470200.zip
)
FetchContent_MakeAvailable(sqlite3_amalgamation)

add_library(sqlite3_static STATIC
    ${sqlite3_amalgamation_SOURCE_DIR}/sqlite3.c
)
target_include_directories(sqlite3_static PUBLIC
    ${sqlite3_amalgamation_SOURCE_DIR}
)

add_library(imgui_dx11 STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)

target_include_directories(imgui_dx11 PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)

add_executable(VesperaDesk WIN32
    src/main.cpp
    src/AppTheme.cpp
    src/AppLauncher.cpp
    src/ClipboardMonitor.cpp
    src/DatabaseManager.cpp
    src/MainWindow.cpp
    src/OutboundDragDrop.cpp
    src/VectorIcons.cpp
)

target_include_directories(VesperaDesk PRIVATE src)
target_link_libraries(VesperaDesk PRIVATE
    imgui_dx11
    sqlite3_static
    d3d11
    dxgi
    d3dcompiler
    dwmapi
    ole32
    shell32
    uuid
)

if(MINGW)
    target_link_options(VesperaDesk PRIVATE -municode)
endif()