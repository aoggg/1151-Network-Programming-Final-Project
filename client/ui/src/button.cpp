#include "button.hpp"
#include <cmath>

Button::Button(Texture2D& texture, Rectangle bounds, const std::string& label, Font& font, float fontSize, Color textColor) :
    texture_(texture), bounds_(bounds), label_(label), font_(font), fontSize_(fontSize), textColor_(textColor) {
    labelSize_ = MeasureTextEx(
        font, label_.c_str(), fontSize_, 2
    );
}

bool Button::Update(bool enabled) {
    if (!enabled) {
        frame_ = 0;
        pressedInside_ = false;
        return false;
    }

    bool hovered = CheckCollisionPointRec(
        GetMousePosition(),
        bounds_
    );

    frame_ = 0;
    
    if (hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        pressedInside_ = true;
    }

    if (hovered) {
        frame_ = 1;

        if (pressedInside_ && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            frame_ = 2;
        }
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        bool clicked = pressedInside_ && hovered;
        pressedInside_ = false;
        return clicked;
    }

    return false;

}

void Button::Draw(bool enabled) const {
    Rectangle source = {
        (float) ((enabled ? frame_ : 0) * 72),
        0,
        72,
        24
    };

    Vector2 labelPosition = {
        std::round(bounds_.x + (bounds_.width - labelSize_.x) / 2),
        std::round(bounds_.y + (bounds_.height - labelSize_.y) / 2)
    };
    
    if (enabled && frame_ == 2) labelPosition.y += 1;

    DrawTexturePro(texture_, source, bounds_, {0, 0}, 0,
                   enabled ? WHITE : Color{190, 200, 200, 255});
    DrawTextEx(font_, label_.c_str(), labelPosition, fontSize_, 2, enabled ? textColor_ : UIColors::Text);
}
