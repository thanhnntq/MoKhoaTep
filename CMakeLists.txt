cmake_minimum_required(VERSION 3.20)

project(MoKhoaTep
    VERSION 0.1.0
    DESCRIPTION "Mo khoa tep - Windows File Unlocker"
    LANGUAGES CXX
)

# --------------------------------------------------------------------------------------------------
# Chinh sach chung
# --------------------------------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Chi build cho Windows
if(NOT WIN32)
    message(FATAL_ERROR "MoKhoaTep chi ho tro Windows.")
endif()

# UNICODE + WIN32_LEAN_AND_MEAN cho moi target
add_compile_definitions(
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
)

# MSVC: dung utf-8 cho source, bat /W4
if(MSVC)
    add_compile_options(/W4 /utf-8 /permissive- /Zc:__cplusplus)
    # /MT - link static runtime de file .exe khong phu thuoc VC redist (tuy chon)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# --------------------------------------------------------------------------------------------------
# Phu thuoc ngoai: Dear ImGui (qua FetchContent)
# --------------------------------------------------------------------------------------------------
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/FetchImGui.cmake)

# --------------------------------------------------------------------------------------------------
# Source list
# --------------------------------------------------------------------------------------------------
set(MKT_SOURCES
    src/main.cpp

    src/app/App.cpp
    src/app/Theme.cpp

    src/ui/MainWindow.cpp
    src/ui/LogPanel.cpp
    src/ui/ConfirmDialog.cpp
    src/ui/TitleBarRegion.cpp
    src/ui/UiKit.cpp

    src/core/LockScanner.cpp
    src/core/HandleCloser.cpp
    src/core/FileOperations.cpp
    src/core/ProcessUtil.cpp
    src/core/NtApi.cpp
    src/core/Privileges.cpp
    src/core/PathUtil.cpp

    src/integration/DragDrop.cpp
    src/integration/CommandLine.cpp
    src/integration/ShellContextMenu.cpp
    src/integration/SystemElevate.cpp

    src/util/Logger.cpp
    src/util/StringConv.cpp
)

set(MKT_HEADERS
    src/app/App.h
    src/app/Theme.h
    src/app/Localization.h

    src/ui/MainWindow.h
    src/ui/LogPanel.h
    src/ui/ConfirmDialog.h
    src/ui/TitleBarRegion.h
    src/ui/UiKit.h

    src/core/FileLockInfo.h
    src/core/LockScanner.h
    src/core/HandleCloser.h
    src/core/FileOperations.h
    src/core/ProcessUtil.h
    src/core/NtApi.h
    src/core/Privileges.h
    src/core/PathUtil.h

    src/integration/DragDrop.h
    src/integration/CommandLine.h
    src/integration/ShellContextMenu.h
    src/integration/SystemElevate.h

    src/util/Logger.h
    src/util/StringConv.h
    src/util/ScopeGuard.h
)

# Resource (manifest + icon + version info)
set(MKT_RC resources/app.rc)

# --------------------------------------------------------------------------------------------------
# Target chinh: MoKhoaTep.exe (Windows GUI)
# --------------------------------------------------------------------------------------------------
add_executable(MoKhoaTep WIN32
    ${MKT_SOURCES}
    ${MKT_HEADERS}
    ${MKT_RC}
)

target_include_directories(MoKhoaTep PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(MoKhoaTep PRIVATE
    imgui_dx11
    # Win32 libs
    d3d11
    dxgi
    d3dcompiler
    user32
    gdi32
    shell32
    ole32
    oleaut32
    uuid
    advapi32
    rstrtmgr   # Restart Manager
    psapi      # EnumProcessModulesEx, GetModuleFileNameExW
    shlwapi
    version
    wtsapi32   # WTSGetActiveConsoleSessionId
    userenv    # CreateEnvironmentBlock
)

set_target_properties(MoKhoaTep PROPERTIES
    OUTPUT_NAME "MoKhoaTep"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    VS_DPI_AWARE "PerMonitor"
)

# MSVC linker tu sinh manifest mac dinh - se conflict voi manifest trong app.rc.
# Tat de chi dung manifest cua chung ta (requireAdministrator).
if(MSVC)
    target_link_options(MoKhoaTep PRIVATE /MANIFEST:NO)
endif()

# IDE folder
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/src PREFIX "Source Files" FILES ${MKT_SOURCES} ${MKT_HEADERS})
source_group("Resources" FILES ${MKT_RC})

# --------------------------------------------------------------------------------------------------
# Target phu: MoKhoaTepScanCli.exe (console) - kiem chung LockScanner khong can GUI.
# Bat bang: cmake -B build -DMKT_BUILD_TESTS=ON
# --------------------------------------------------------------------------------------------------
option(MKT_BUILD_TESTS "Build cong cu dong lenh kiem chung scanner" OFF)

if(MKT_BUILD_TESTS)
    add_executable(MoKhoaTepScanCli
        tests/scan_cli.cpp
        src/core/LockScanner.cpp
        src/core/HandleCloser.cpp
        src/core/ProcessUtil.cpp
        src/core/NtApi.cpp
        src/core/Privileges.cpp
        src/core/PathUtil.cpp
        src/util/Logger.cpp
        src/util/StringConv.cpp
    )
    target_include_directories(MoKhoaTepScanCli PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(MoKhoaTepScanCli PRIVATE
        user32 shell32 ole32 advapi32 rstrtmgr psapi shlwapi version
    )
    set_target_properties(MoKhoaTepScanCli PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
endif()

# --------------------------------------------------------------------------------------------------
# Tom tat
# --------------------------------------------------------------------------------------------------
message(STATUS "===== MoKhoaTep =====")
message(STATUS "Compiler   : ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "Build type : ${CMAKE_BUILD_TYPE}")
message(STATUS "Output dir : ${CMAKE_BINARY_DIR}/bin")
message(STATUS "=====================")
