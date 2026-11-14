#include "widgets.hpp"

#include <algorithm>

namespace Rayplayer
{
// ---------- MOUSE EVENT ----------

MouseEvent::MouseEvent(MouseButton button)
{
    pos      = GetMousePosition();
    pressed  = IsMouseButtonPressed(button);
    down     = IsMouseButtonDown(button);
    released = IsMouseButtonReleased(button);
}

// ---------- SLIDER ----------

bool Slider::isDragged(const MouseEvent &event)
{
    if (isDragging)
    {
        const float val = bounds.width > 0.0f ? (event.pos.x - bounds.x) / bounds.width : 0.0f;
        value           = std::clamp(static_cast<double>(val), 0.0, 1.0);
        if (event.released) { isDragging = false; }
    }
    else
    {
        Rectangle hitRect{bounds.x - 4.0f, bounds.y - 4.0f, bounds.width + 8.0f, bounds.height + 8.0f};
        bool isHovered = CheckCollisionPointRec(event.pos, hitRect) || CheckCollisionPointCircle(event.pos, handleCenter, handleRadius);
        if (isHovered && event.pressed)
        {
            isDragging      = true;
            const float val = bounds.width > 0.0f ? (event.pos.x - bounds.x) / bounds.width : 0.0f;
            value           = std::clamp(static_cast<double>(val), 0.0, 1.0);
        }
    }
    return isDragging;
}

void Slider::draw()
{
    DrawRectangleRounded(bounds, 1.0f, 4, trackColor);

    Rectangle fillRect = bounds;
    fillRect.width     = fillRect.width * static_cast<float>(value);
    DrawRectangleRounded(fillRect, 1.0f, 4, fillColor);

    handleCenter = {bounds.x + fillRect.width, bounds.y + bounds.height * 0.5f};
    DrawCircleV(handleCenter, handleRadius, handleColor);
}

// ---------- LABEL ----------

Label::~Label() { UnloadFont(font); }

void Label::draw() { DrawTextEx(font, text.c_str(), Vector2{bounds.x, bounds.y}, font.baseSize, 1.0f, Color{255, 255, 255, 255}); }
}