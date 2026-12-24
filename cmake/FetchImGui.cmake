# Tai Dear ImGui (nhanh docking) qua FetchContent va xay 1 static lib goi la imgui_dx11
# bao gom: imgui core + backend win32 + backend dx11.

include(FetchContent)

set(IMGUI_TAG "v1.91.5-docking" CACHE STRING "Dear ImGui git tag/branch")

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        ${IMGUI_TAG}
    GIT_SHALLOW    TRUE
    SOURCE_DIR     "${CMAKE_SOURCE_DIR}/external/imgui"
)

FetchContent_MakeAvailable(imgui)

set(IMGUI_DIR ${imgui_SOURCE_DIR})

add_library(imgui_dx11 STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)

target_include_directories(imgui_dx11 PUBLIC
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_compile_definitions(imgui_dx11 PUBLIC
    IMGUI_DEFINE_MATH_OPERATORS
)

# imgui khong phu hop voi /W4, ha ve /W3 cho rieng target nay
if(MSVC)
    target_compile_options(imgui_dx11 PRIVATE /W3 /wd4505 /wd4244 /wd4267)
endif()

target_link_libraries(imgui_dx11 PUBLIC
    d3d11
    dxgi
    d3dcompiler
)
