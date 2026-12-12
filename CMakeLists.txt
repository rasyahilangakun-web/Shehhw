cmake_minimum_required(VERSION 3.22)
project(roblox_mod_menu LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

# third_party/imgui : Dear ImGui v1.90.9
# third_party/Dobby  : inline hook library, pin the commit you verified on your device
set(DOBBY_GENERATE_SHARED OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/Dobby)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)
add_library(imgui STATIC
  ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_ES3 IMGUI_DISABLE_OBSOLETE_FUNCTIONS)

add_library(roblox_mod_menu SHARED
  src/Memory.cpp src/Snapshot.cpp src/Esp.cpp src/Overlay.cpp src/Main.cpp)
target_include_directories(roblox_mod_menu PRIVATE src)
target_link_libraries(roblox_mod_menu PRIVATE imgui dobby EGL GLESv3 log dl android)
