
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
    client/ui/src/ui_assets.cpp
)

target_include_directories(client_ui PUBLIC client/ui/include)
target_link_libraries(client_ui PUBLIC raylib)

add_executable(gui_preview client/ui/preview.cpp)
target_link_libraries(gui_preview PRIVATE client_ui)

add_executable(gui_client EXCLUDE_FROM_ALL
    client/ui/gui_main.cpp
    client/src/network.c
    client/src/protocol.c
    client/src/client_state.c
)
target_include_directories(gui_client PRIVATE client/include unpv13e/lib)
target_link_libraries(gui_client PRIVATE client_ui "${CMAKE_CURRENT_SOURCE_DIR}/unpv13e/libunp.a")
