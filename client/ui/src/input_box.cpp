#include "input_box.hpp"
#include "ui_color.hpp"

#include <cmath>

namespace {
constexpr float letterSpacing = 2;
constexpr float inputPadding = 12;
constexpr std::size_t maxCharacters = 10;
}

InputBox::InputBox(Texture2D& texture, Rectangle bounds, Font& font, float fontSize)
    : texture_(texture), bounds_(bounds), font_(font), fontSize_(fontSize) {}

bool InputBox::Update() {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        focused_ = CheckCollisionPointRec(GetMousePosition(), bounds_);
        if (focused_) {
            SetError(false);
            cursorResetTime_ = GetTime();
        }
    }
    if (!focused_) return false;

    bool edited = false;
    for (int codepoint = GetCharPressed(); codepoint != 0; codepoint = GetCharPressed()) {
        const bool alphanumeric = (codepoint >= '0' && codepoint <= '9') ||
                                  (codepoint >= 'A' && codepoint <= 'Z') ||
                                  (codepoint >= 'a' && codepoint <= 'z');
        if (!alphanumeric || text_.size() >= maxCharacters) continue;

        text_.push_back(static_cast<char>(codepoint));
        if (MeasureTextEx(font_, text_.c_str(), fontSize_, letterSpacing).x >
            bounds_.width - 2 * inputPadding) {
            text_.pop_back();
            continue;
        }
        edited = true;
    }

    if (!text_.empty() && (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))) {
        text_.pop_back();
        edited = true;
    }

    if (edited) {
        SetError(false);
        cursorResetTime_ = GetTime();
    }

    return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
}

void InputBox::Draw() const {
    int frame = 0;
    if (error_) frame = 2;
    else if (focused_) frame = 1;

    const float frameWidth = texture_.width / 3.0f;
    const Rectangle source = {
        frame * frameWidth,
        0,
        frameWidth,
        static_cast<float>(texture_.height)
    };

    DrawTexturePro(texture_, source, bounds_, {0, 0}, 0, WHITE);

    const bool showPlaceholder = text_.empty() && !focused_;
    const char *displayText = showPlaceholder ? "輸入房號" : text_.c_str();
    const Vector2 textSize = MeasureTextEx(font_, displayText, fontSize_, letterSpacing);
    const Vector2 textPosition = {
        std::round(bounds_.x + (bounds_.width - textSize.x) / 2),
        std::round(bounds_.y + (bounds_.height - fontSize_) / 2)
    };
    DrawTextEx(font_, displayText, textPosition, fontSize_, letterSpacing,
               showPlaceholder ? UIColors::Placeholder : UIColors::Text);

    if (focused_ && std::fmod(GetTime() - cursorResetTime_, 1.0) < 0.5) {
        const int cursorX = static_cast<int>(std::round(textPosition.x + textSize.x + 2));
        DrawRectangle(cursorX, static_cast<int>(textPosition.y), 2,
                      static_cast<int>(fontSize_), UIColors::Text);
    }
}

const std::string& InputBox::GetText() const {
    return text_;
}

void InputBox::SetError(bool error) {
    error_ = error;
}
