cmake_minimum_required(VERSION 3.20)
project(fc3_mod_menu LANGUAGES CXX C RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Force static MSVC runtime (/MT) so the proxy DLL has zero extra VC++ redist dependencies
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
set(MINHOOK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/minhook")

set(IMGUI_SOURCES
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_win32.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_dx11.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_dx9.cpp"
)

set(MINHOOK_SOURCES
    "${MINHOOK_DIR}/src/buffer.c"
    "${MINHOOK_DIR}/src/hook.c"
    "${MINHOOK_DIR}/src/trampoline.c"
    "${MINHOOK_DIR}/src/hde/hde32.c"
)

set(MOD_SOURCES
    "src/dinput8_proxy.cpp"
    "src/dinput8.def"
    "src/version.rc"
    "src/core/logger.cpp"
    "src/core/config.cpp"
    "src/core/memory.cpp"
    "src/core/feature_tracker.cpp"
    "src/engine/fc3_engine.cpp"
    "src/render/render_hook.cpp"
    "src/ui/localization.cpp"
    "src/ui/menu_ui.cpp"
)

add_library(dinput8 SHARED ${MOD_SOURCES} ${IMGUI_SOURCES} ${MINHOOK_SOURCES})

target_include_directories(dinput8 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends"
    "${MINHOOK_DIR}/include"
)

target_compile_definitions(dinput8 PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
)

target_link_libraries(dinput8 PRIVATE
    d3d11
    dxgi
    d3d9
    windowscodecs
    shell32
    ole32
    user32
    gdi32
    psapi
)

set_target_properties(dinput8 PROPERTIES
    OUTPUT_NAME "dinput8"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/.."
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_CURRENT_SOURCE_DIR}/.."
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_CURRENT_SOURCE_DIR}/.."
)
