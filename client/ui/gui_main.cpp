#include "lobby.hpp"
#include "character_selection.hpp"
#include "main_menu.hpp"
#include "ui_assets.hpp"
#include "ui_color.hpp"

extern "C" {
#include "network.h"
#include "output.h"
}

#include <cerrno>
#include <csignal>
#include <poll.h>
#include <string>
#include <string_view>
#include <unistd.h>

namespace {
struct GuiReply {
    bool leftRoom = false;
    bool joinFailed = false;
    const char* error = nullptr;
};

GuiReply reply;

LobbyState MakeLobbyState(const ClientState& client) {
    LobbyState state;
    state.roomId = std::to_string(client.room_id);
    for (std::size_t i = 0; i < state.players.size(); ++i) {
        const int id = static_cast<int>(i);
        const unsigned playerBit = 1u << id;
        state.players[i] = {"PLAYER " + std::to_string(id),
                            (client.present & playerBit) != 0,
                            client.player_id == id,
                            (client.is_ready & playerBit) != 0};
    }
    return state;
}

// Wire IDs 0..3 map to the four cards in this explicit order.
constexpr std::array<CharacterId, 4> serverCharacters = {
    CharacterId::Coral, CharacterId::Honey, CharacterId::Sage, CharacterId::Mist
};

CharacterSelectionState MakeSelectionState(const ClientState& client) {
    CharacterSelectionState state;
    state.localSlot = client.player_id;
    state.selectionOpen = client.state == CLIENT_CHARACTER_SELECT;
    state.cancelAllowed = false;
    for (std::size_t i = 0; i < state.players.size(); ++i) {
        auto& player = state.players[i];
        player.occupied = (client.present & (1u << i)) != 0;
        const int character = client.character_id[i];
        if (player.occupied && character >= 0 && character < MAX_CHARACTER)
            player.confirmed = serverCharacters[character];
    }
    return state;
}

bool ReceiveIfReady(int socket, NetworkReceiveBuffer& buffer, ClientState& client) {
    pollfd entry{socket, POLLIN, 0};
    const int result = poll(&entry, 1, 0);
    if (result < 0) return errno == EINTR;
    if (result == 0) return true;
    if (entry.revents & POLLIN) return network_receive(socket, &buffer, &client) > 0;
    return (entry.revents & (POLLERR | POLLHUP | POLLNVAL)) == 0;
}
}

// The GUI supplies the output callbacks used by the C protocol. Keep display
// data in ClientState and use the wire response for actions it doesn't track.
extern "C" void output_server_msg(const char* message) {
    TraceLog(LOG_INFO, "[RECV] %s", message);
    const std::string_view line(message);
    if (line.rfind("OK ROOM_LEAVE ", 0) == 0) {
        reply.leftRoom = true;
    } else if (line.rfind("ERROR ROOM_JOIN ", 0) == 0) {
        reply.joinFailed = true;
        if (line == "ERROR ROOM_JOIN ROOM_FULL") reply.error = "Room is full";
        else if (line == "ERROR ROOM_JOIN ROOM_NOT_FOUND") reply.error = "Room not found";
        else if (line == "ERROR ROOM_JOIN INVALID_ROOM_ID") reply.error = "Invalid room ID";
        else reply.error = "Could not join room";
    } else if (line.rfind("ERROR ROOM_CREATE ", 0) == 0) {
        reply.error = "Could not create room";
    } else if (line.rfind("ERROR ROOM_LEAVE ", 0) == 0) {
        reply.error = "Could not leave room";
    } else if (line.rfind("ERROR SELECT ", 0) == 0) {
        reply.error = "Selection rejected - choose an available character";
    } else if (line.rfind("ERROR READY ", 0) == 0) {
        reply.error = "Could not ready";
    }
}

extern "C" void output_error(const char* message) {
    TraceLog(LOG_WARNING, "%s", message);
}

extern "C" void output_sent_msg(const char* message) {
    TraceLog(LOG_INFO, "[SEND] %s", message);
}

extern "C" void output_client_state(ClientState*) {}

int main(int argc, char* argv[]) {
    if (argc > 2) {
        fprintf(stderr, "usage: gui_client [server-ip]\n");
        return 1;
    }

    std::signal(SIGPIPE, SIG_IGN);
    int socket = connect_to_server(argc == 2 ? argv[1] : "127.0.0.1");
    ClientState client{};
    init_client(&client);
    NetworkReceiveBuffer receiveBuffer{};

    InitWindow(960, 720, "Bomberman");
    SetTargetFPS(60);
    UiAssets assets;
    if (!assets.Load()) {
        assets.Unload();
        CloseWindow();
        close(socket);
        return 1;
    }

    MainMenu menu(assets.blueButton, assets.input, assets.font);
    Lobby lobby(assets.playerCard, assets.blueButton, assets.redButton, assets.font);
    CharacterSelection selection(assets.characterCard, assets.blueButton, assets.redButton,
                                 assets.font, assets.font10, assets.font8, assets.characterSprites);
    const char* status = nullptr;

    while (!WindowShouldClose()) {
        const GameState previousState = client.state;
        reply = {};
        if (socket >= 0 && !ReceiveIfReady(socket, receiveBuffer, client)) {
            close(socket);
            socket = -1;
            init_client(&client);
            status = "Server disconnected";
        } else if (reply.leftRoom) {
            init_client(&client);
            status = nullptr;
        }
        // The current server uses a fixed 10-second phase, but sends no deadline.
        // This display estimates remaining time from receipt of its phase event.
        if (client.state == CLIENT_CHARACTER_SELECT && previousState != CLIENT_CHARACTER_SELECT)
            selection.StartCountdown(10.0);
        else if (client.state != CLIENT_CHARACTER_SELECT)
            selection.SetCountdownDeadline(std::nullopt);

        if (reply.error) status = reply.error;
        if (reply.joinFailed) menu.SetJoinError(true);

        const bool inRoom = client.room_id >= 0;
        std::string command;
        const bool showSelection = inRoom && client.state >= CLIENT_CHARACTER_SELECT;
        if (showSelection) {
            selection.SetState(MakeSelectionState(client));
            const auto request = selection.Update();
            if (request.action == CharacterSelectionAction::ConfirmRequested && request.character) {
                for (std::size_t id = 0; id < serverCharacters.size(); ++id) {
                    if (serverCharacters[id] == *request.character)
                        command = "SELECT " + std::to_string(id) + "\n";
                }
            }
        } else if (inRoom) {
            lobby.SetState(MakeLobbyState(client));
            const LobbyAction action = lobby.Update();
            if (action == LobbyAction::LeaveRequested) command = "ROOM_LEAVE\n";
            if (action == LobbyAction::ToggleReadyRequested && client.state == CLIENT_LOBBY &&
                client.player_id >= 0 && client.player_id < MAX_PLAYER &&
                (client.is_ready & (1u << client.player_id)) == 0) {
                command = "READY\n";
            }
        } else {
            const MenuRequest request = menu.Update();
            if (request.action == MenuAction::CreateRoom) command = "ROOM_CREATE\n";
            if (request.action == MenuAction::JoinRoom)
                command = "ROOM_JOIN " + std::to_string(request.roomId) + "\n";
        }

        if (socket >= 0 && !command.empty()) {
            if (network_sent(socket, command.c_str()) < 0) {
                close(socket);
                socket = -1;
                init_client(&client);
                status = "Server disconnected";
            } else {
                status = nullptr;
            }
        }

        BeginDrawing();
        ClearBackground(UIColors::Background);
        if (client.room_id >= 0 && client.state >= CLIENT_CHARACTER_SELECT) {
            selection.Draw(status ? status : client.state == CLIENT_GAME_START ?
                           "GAME START - WAITING FOR GAME SCREEN" :
                           client.state == CLIENT_GAME_END ? "GAME ENDED" : "SERVER CONNECTED");
        } else if (client.room_id >= 0) {
            lobby.Draw(status ? status : "");
        } else {
            constexpr Color connected = {83, 137, 111, 255};
            menu.Draw(status ? status : "Server Connected", status ? UIColors::Error : connected);
        }
        EndDrawing();
    }

    assets.Unload();
    CloseWindow();
    if (socket >= 0) close(socket);
    return 0;
}
