#include "gui_frontend.hpp"
#include "ui_color.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr Rectangle errorPanel = {160, 160, 640, 400};
std::vector<std::string> PopupLines(const Font& font, const std::string& text, float size, float width) {
    std::vector<std::string> lines;
    std::string line;
    for (std::size_t i = 0; i < text.size();) {
        int bytes = 0;
        GetCodepointNext(text.c_str() + i, &bytes);
        if (bytes <= 0) bytes = 1;
        const auto glyph = text.substr(i, static_cast<std::size_t>(bytes));
        i += static_cast<std::size_t>(bytes);
        if (glyph == "\n") { lines.push_back(line); line.clear(); continue; }
        if (glyph == "\r") continue;
        if (!line.empty() && MeasureTextEx(font, (line + glyph).c_str(), size, 2).x > width) {
            lines.push_back(line); line.clear();
        }
        line += glyph;
    }
    lines.push_back(line);
    return lines;
}
}

GuiFrontend::GuiFrontend(UiAssets& a)
    : menu_(a.blueButton, a.input, a.font),
      lobby_(a.playerCard, a.blueButton, a.redButton, a.font),
      selection_(a.characterCard, a.blueButton, a.redButton, a.font, a.font10, a.font8, a.characterSprites),
      reveal_(a.font, a.font8, a.font10, a.characterSprites),
      results_(a),
      game_(a.font8, a.characterSprites),
      errorOk_(a.blueButton, {372, 472, 216, 72}, "OK", a.font, 32, UIColors::ButtonText),
      popupBaseFont_(a.font) {}
bool GuiFrontend::Load() { return game_.Load(); }
void GuiFrontend::Unload() {
    if (popupFont_.texture.id) UnloadFont(popupFont_);
    popupFont_ = {}; popupText_.clear();
    game_.Unload();
}
std::vector<GuiEffectEvent> GuiFrontend::TakePendingEffects() { return game_.TakePendingEffects(); }
void GuiFrontend::ApplyFrame(const GuiFrame& frame, bool newStage) {
    const bool enteringResults=frame.screen==GUI_RESULTS && (screen_!=GUI_RESULTS || newStage);
    // Display-only estimate, anchored to the first received Select_Character
    // snapshot. Member/choice/permission/clock updates never restart this phase.
    if (frame.game.phase == Select_Character) {
        if (!inSelectionPhase_ || newStage || selectionStage_ != frame.game.stageId)
            selectionEstimateDeadline_ = GetTime() + 10.0;
        inSelectionPhase_ = true;
        selectionStage_ = frame.game.stageId;
    } else {
        inSelectionPhase_ = false;
        selectionEstimateDeadline_.reset();
    }
    if (frame.error.active && (!error_.active || error_.error_id != frame.error.error_id)) {
        popupScroll_ = 0;
        popupWheel_ = 0;
        errorOk_.Update(false);
        menu_.CancelInteraction(); lobby_.CancelInteraction(); selection_.CancelInteraction(); game_.CancelInteraction(); results_.CancelInteraction();
    }
    if (newStage || frame.screen != screen_) game_.Reset();
    screen_ = frame.screen;
    status_ = frame.status;
    statusColor_ = frame.statusColor;
    error_ = frame.error;
    if (IsErrorPopupVisible()) {
        const std::string text = std::string(frame.error.title) + "\n" + frame.error.message;
        if (text != popupText_ && popupBaseFont_.texture.id) {
            if (popupFont_.texture.id) UnloadFont(popupFont_);
            popupFont_ = {};
            int count = 0;
            int* codepoints = LoadCodepoints((text + " SCROLL TO READ").c_str(), &count);
            popupFont_ = LoadFontEx("client/assets/fusion-pixel-12px.ttf", 16, codepoints, count);
            UnloadCodepoints(codepoints);
            if (popupFont_.texture.id == GetFontDefault().texture.id) popupFont_ = {};
            if (popupFont_.texture.id) SetTextureFilter(popupFont_.texture, TEXTURE_FILTER_POINT);
            popupText_ = text;
        }
    }
    menu_.SetPermissions(frame.allowed.create_room != 0, frame.allowed.join_room != 0);
    menu_.SetJoinError(frame.joinError);
    lobby_.SetState(frame.lobby);
    selection_.SetState(frame.selection);
    selection_.SetCountdownDeadline(inSelectionPhase_ ? selectionEstimateDeadline_ : frame.selectionDeadline);
    reveal_.SetState(frame.selection);
    if (frame.screen == GUI_GAME) game_.SetState(frame.game);
    if (frame.screen == GUI_RESULTS) results_.SetState(frame.results, enteringResults);
}
bool GuiFrontend::IsErrorPopupVisible() const {
    return error_.active && dismissedErrors_.find(error_.error_id) == dismissedErrors_.end();
}
std::vector<GuiIntent> GuiFrontend::Update() {
    std::vector<GuiIntent> intents;
    const auto emit = [&](int type, int room = -1, int character = -1) {
        GuiIntent intent{};
        intent.type = type; intent.room_id = room; intent.character_id = character;
        intent.direction = GUI_NO_DIRECTION;
        intents.push_back(intent);
    };
    const auto neutral = [&] {
        emit(GUI_INTENT_MOVE_INPUT);
    };
    const auto gameInput = [&](bool presentation) {
        if (presentation) game_.UpdatePresentation();
        const auto input = game_.ReadMovementInput();
        GuiIntent intent{};
        intent.type = GUI_INTENT_MOVE_INPUT;
        intent.room_id = intent.character_id = -1;
        intent.direction = input.preferred ? static_cast<int>(*input.preferred) : GUI_NO_DIRECTION;
        intent.held_directions = input.held;
        intent.pressed_directions = input.pressed;
        intent.released_directions = input.released;
        intents.push_back(intent);
        if (IsKeyPressed(KEY_SPACE)) emit(GUI_INTENT_PUT_BOMB);
        if (IsKeyPressed(KEY_Q)) emit(GUI_INTENT_USE_SKILL);
    };
    if (IsErrorPopupVisible()) {
        const bool blocking = error_.blocking != 0;
        const bool inside = CheckCollisionPointRec(GetMousePosition(), errorPanel);
        const Font& font = popupFont_.texture.id ? popupFont_ : popupBaseFont_;
        const auto lines = PopupLines(font, error_.message, 16, 576);
        const int maxScroll = std::max(0, static_cast<int>(lines.size()) - 8);
        if (inside) {
            popupWheel_ += GetMouseWheelMove();
            const int steps = static_cast<int>(popupWheel_);
            popupScroll_ -= steps; popupWheel_ -= steps;
        }
        popupScroll_ = std::clamp(popupScroll_, 0, maxScroll);
        const bool clicked = errorOk_.Update();
        const bool acknowledged = clicked || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
        if (acknowledged) {
            emit(GUI_INTENT_DISMISS_ERROR);
            intents.back().error_id = error_.error_id;
            dismissedErrors_.insert(error_.error_id);
        }
        if (blocking || inside || acknowledged) {
            if (!blocking && screen_ == GUI_GAME) gameInput(false);
            else {
                if (screen_ == GUI_GAME) (void)game_.ReadMovementInput();
                neutral(); // Explicitly stop any movement C was repeating before the popup.
            }
            return intents; // No Enter/OK click-through into room/selection controls.
        }
    }
    switch (screen_) {
        case GUI_MENU: {
            const auto request = menu_.Update();
            if (request.action == MenuAction::CreateRoom) emit(GUI_INTENT_CREATE_ROOM);
            if (request.action == MenuAction::JoinRoom) emit(GUI_INTENT_JOIN_ROOM, request.roomId);
            break;
        }
        case GUI_LOBBY: {
            const auto request = lobby_.Update();
            if (request == LobbyAction::LeaveRequested) emit(GUI_INTENT_LEAVE_ROOM);
            if (request == LobbyAction::ReadyRequested) emit(GUI_INTENT_READY);
            if (request == LobbyAction::UnreadyRequested) emit(GUI_INTENT_UNREADY);
            break;
        }
        case GUI_SELECTION: {
            const auto request = selection_.Update();
            if (request.action == CharacterSelectionAction::PreviewRequested && request.character)
                emit(GUI_INTENT_PREVIEW_CHARACTER, -1, static_cast<int>(*request.character));
            if (request.action == CharacterSelectionAction::ConfirmRequested && request.character)
                emit(GUI_INTENT_CONFIRM_CHARACTER, -1, static_cast<int>(*request.character));
            if (request.action == CharacterSelectionAction::CancelRequested) emit(GUI_INTENT_CANCEL_CHARACTER);
            break;
        }
        case GUI_GAME: {
            // Report physical input even while disallowed/dead so C can stop held
            // movement and decide requests itself. This is NOT one MOVE per frame.
            gameInput(true);
            break;
        }
        case GUI_REVEAL:
            break; // No selection changes, confirmation, timer or automatic transition.
        case GUI_RESULTS: {
            const auto action=results_.Update();
            if(action==ResultsAction::LeaveRoom) emit(GUI_INTENT_LEAVE_ROOM);
            if(action==ResultsAction::BackToRoom) emit(GUI_INTENT_BACK_TO_ROOM);
            break;
        }
    }
    if (screen_ != GUI_GAME) {
        GuiIntent neutral{}; neutral.type = GUI_INTENT_MOVE_INPUT;
        neutral.direction = GUI_NO_DIRECTION; neutral.room_id = neutral.character_id = -1;
        intents.push_back(neutral); // Clear C's held movement on a screen transition.
    }
    return intents;
}
void GuiFrontend::Draw() const {
    ClearBackground(screen_==GUI_GAME?game_.GetBackgroundColor():UIColors::Background);
    switch (screen_) {
        case GUI_MENU: menu_.Draw(status_.c_str(), statusColor_); break;
        case GUI_LOBBY: lobby_.Draw(status_.c_str(), statusColor_); break;
        case GUI_SELECTION: selection_.Draw(status_.c_str(), statusColor_); break;
        case GUI_GAME: game_.Draw(status_.c_str(), statusColor_); break;
        case GUI_REVEAL: reveal_.Draw(); break;
        case GUI_RESULTS: results_.Draw(status_.c_str(), statusColor_); break;
    }
    if (IsErrorPopupVisible()) DrawErrorPopup();
}

void GuiFrontend::DrawErrorPopup() const {
    DrawRectangle(0, 0, 960, 720, {75, 82, 96, 128});
    DrawRectangleRec({157,157,646,406}, UIColors::Text);
    DrawRectangleRec(errorPanel, UIColors::Background);
    const Color accent = error_.severity == GUI_ERROR_NOTICE ? UIColors::Mist : UIColors::TimerExpired;
    DrawRectangleRec({160,160,640,6}, accent);
    const Font& font = popupFont_.texture.id ? popupFont_ : popupBaseFont_;
    const float titleSize = MeasureTextEx(font, error_.title, 32, 2).x <= 576 ? 32 : 16;
    const auto titleLines = PopupLines(font, error_.title, titleSize, 576);
    for (std::size_t i=0; i<std::min<std::size_t>(titleLines.size(),2); ++i) {
        const auto measured = MeasureTextEx(font,titleLines[i].c_str(),titleSize,2);
        DrawTextEx(font,titleLines[i].c_str(),{std::round((960-measured.x)/2),184+i*(titleSize+4)},titleSize,2,accent);
    }
    const auto lines = PopupLines(font,error_.message,16,576);
    for (int i=0; i<8 && popupScroll_+i<static_cast<int>(lines.size()); ++i)
        DrawTextEx(font,lines[popupScroll_+i].c_str(),{192,272.0f+i*22},16,2,UIColors::Text);
    if (lines.size()>8) DrawTextEx(font,"SCROLL TO READ",{192,452},16,2,UIColors::SecondaryText);
    errorOk_.Draw();
}
