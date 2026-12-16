
cmake_minimum_required(VERSION 3.16)

project(Bomberman LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

add_subdirectory(external/raylib)

add_library(client_ui STATIC
    client/ui/gui_main.cpp
    client/ui/src/button.cpp
    client/ui/src/input_box.cpp
    client/ui/src/player_card.cpp
    client/ui/src/lobby.cpp
    client/ui/src/main_menu.cpp
    client/ui/src/character_selection.cpp
    client/ui/src/gui_frontend.cpp
    client/ui/src/game_results.cpp
    client/ui/src/game_view.cpp
    client/ui/src/ui_assets.cpp
)

target_include_directories(client_ui PUBLIC client/ui/include "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(client_ui PUBLIC raylib)

add_executable(gui_preview client/ui/preview.cpp)
target_link_libraries(gui_preview PRIVATE client_ui)

# GUI-only offline harness. Network integration is owned by the C client author.
add_executable(gui_client EXCLUDE_FROM_ALL client/ui/gui_demo.cpp)
target_link_libraries(gui_client PRIVATE client_ui)

add_executable(connected_client EXCLUDE_FROM_ALL
    client/src/main.c
    client/src/client_gui.c
    client/src/client_state.c
    client/src/game_protocol.c
    client/src/skill_protocol.c
    client/src/network.c
    client/src/output.c
    client/src/protocol.c
)
target_include_directories(connected_client PRIVATE client/include unpv13e/lib)
file(GLOB GAME_MAP_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/maps/map*.txt")
list(LENGTH GAME_MAP_FILES GAME_MAP_COUNT)
target_compile_definitions(connected_client PRIVATE
    MAP_DIR="${CMAKE_CURRENT_SOURCE_DIR}/maps"
    MAP_COUNT=${GAME_MAP_COUNT}
)
target_compile_options(connected_client PRIVATE
    "$<$<COMPILE_LANG_AND_ID:C,AppleClang,Clang,GNU>:-Wall;-Wextra>"
)
target_link_libraries(connected_client PRIVATE client_ui "${CMAKE_CURRENT_SOURCE_DIR}/unpv13e/libunp.a")

# Preserve the executable path used by client/Makefile.
add_custom_target(client_main
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "$<TARGET_FILE:connected_client>" "${CMAKE_CURRENT_SOURCE_DIR}/client/main"
    DEPENDS connected_client
    VERBATIM
)

add_executable(gui_game_test EXCLUDE_FROM_ALL tests/test_gui_game.cpp)
target_link_libraries(gui_game_test PRIVATE client_ui)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(gui_game_test PRIVATE -UNDEBUG)
endif()
