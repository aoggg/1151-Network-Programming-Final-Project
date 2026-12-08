
cmake_minimum_required(VERSION 3.16)

project(Bomberman LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

add_subdirectory(external/raylib)

add_library(client_ui STATIC
    client/ui/src/button.cpp
    client/ui/src/input_box.cpp
    client/ui/src/player_card.cpp
    client/ui/src/lobby.cpp
    client/ui/src/main_menu.cpp
    client/ui/src/character_selection.cpp
    client/ui/src/gui_frontend.cpp
    client/ui/src/game_view.cpp
    client/ui/src/ui_assets.cpp
)

target_include_directories(client_ui PUBLIC client/ui/include "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(client_ui PUBLIC raylib)

add_executable(gui_preview client/ui/preview.cpp)
target_link_libraries(gui_preview PRIVATE client_ui)

# GUI-only offline harness. Network integration is owned by the C client author.
add_executable(gui_client EXCLUDE_FROM_ALL client/ui/gui_main.cpp)
target_link_libraries(gui_client PRIVATE client_ui)

add_executable(gui_game_test EXCLUDE_FROM_ALL tests/test_gui_game.cpp)
target_link_libraries(gui_game_test PRIVATE client_ui)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(gui_game_test PRIVATE -UNDEBUG)
endif()
