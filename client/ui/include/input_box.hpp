#pragma once

#include "raylib.h"
#include <string>

class InputBox {
public:
    InputBox(Texture2D& texture, Rectangle bounds,
             Font& font, float fontSize);
    
    bool Update();
    void Draw() const;
    
    const std::string& GetText() const;

    void SetError(bool error);

private:
    Texture2D& texture_;
    Rectangle bounds_;
    Font& font_;
    float fontSize_;
    std::string text_;
    bool focused_ = false;
    bool error_ = false;
    double cursorResetTime_ = 0;
};
