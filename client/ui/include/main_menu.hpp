#pragma once

#include "button.hpp"
#include "input_box.hpp"
#include <string>

enum class MenuAction { None, CreateRoom, JoinRoom };

struct MenuRequest {
    MenuAction action = MenuAction::None;
    int roomId = 0;
};

class MainMenu {
public:
    MainMenu(Texture2D& buttonTexture, Texture2D& inputTexture, Font& font);
    MenuRequest Update();
    void Draw(const char* status, Color statusColor) const;
    void SetJoinError(bool error);
    void SetPermissions(bool create, bool join);
    void CancelInteraction() { createButton_.CancelPress(); joinButton_.CancelPress(); }

private:
    Font& font_;
    Button createButton_;
    Button joinButton_;
    InputBox roomInput_;
    bool createAllowed_ = true, joinAllowed_ = true;
};
