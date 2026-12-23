cmake_minimum_required(VERSION 3.16)
project(bnuyware CXX)
set(CMAKE_CXX_STANDARD 17)

include(FetchContent)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.91.9)
FetchContent_MakeAvailable(imgui)

add_executable(bnuyware main.cpp
    ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(bnuyware PRIVATE ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(bnuyware PRIVATE d3d11 dxgi d3dcompiler dwmapi)
# GUI app (no console window); keep main() as the entry point
set_target_properties(bnuyware PROPERTIES WIN32_EXECUTABLE TRUE)
target_link_options(bnuyware PRIVATE /ENTRY:mainCRTStartup)
add_custom_command(TARGET bnuyware POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_SOURCE_DIR}/background.jpg ${CMAKE_SOURCE_DIR}/bnuy.png $<TARGET_FILE_DIR:bnuyware>)
add_custom_command(TARGET bnuyware POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/sounds $<TARGET_FILE_DIR:bnuyware>/sounds)
add_custom_command(TARGET bnuyware POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/games $<TARGET_FILE_DIR:bnuyware>/games)
