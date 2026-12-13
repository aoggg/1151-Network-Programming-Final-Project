#pragma once

#include "raylib.h"
#include "ui_color.hpp"
#include <string>

class Button {
public:
    Button(Texture2D& texture,
           Rectangle bounds,
           const std::string& label,
           Font& font,
           float fontSize,
           Color textColor);
    
    bool Update(bool enabled = true);

    void Draw(bool enabled = true) const;
    void CancelPress() { frame_ = 0; pressedInside_ = false; }

private:
    Texture2D& texture_;
    Rectangle bounds_;
    std::string label_;
    Font& font_;
    float fontSize_;
    Color textColor_;

    int frame_ = 0;
    Vector2 labelSize_;
    bool pressedInside_ = false;
};
