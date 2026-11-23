#include "widgets.hpp"

#include "lunasvg.h"

#include <algorithm>
#include <cstring>

namespace Rayplayer
{
Font loadFontRes(const unsigned char *font, int32_t dataSize, int32_t fontSize)
{ return LoadFontFromMemory(".ttf", font, dataSize, fontSize, nullptr, 0); }

Texture2D loadIconRes(const char *icon, int32_t width, int32_t height)
{
    std::unique_ptr<lunasvg::Document> document = lunasvg::Document::loadFromData(icon);
    if (!document) { return Texture2D{.id = 0}; }

    if ((width <= 0) || (height <= 0))
    {
        width  = static_cast<int32_t>(document->width());
        height = static_cast<int32_t>(document->height());
    }

    lunasvg::Bitmap bitmap = document->renderToBitmap(width, height);
    if (bitmap.isNull()) { return Texture2D{.id = 0}; }

    bitmap.convertToRGBA();

    std::size_t dataSize = bitmap.width() * bitmap.height() * 4;
    void *pixelData      = RL_MALLOC(dataSize);
    std::memcpy(pixelData, bitmap.data(), dataSize);

    Image image{.data    = pixelData,
                .width   = static_cast<int32_t>(bitmap.width()),
                .height  = static_cast<int32_t>(bitmap.height()),
                .mipmaps = 1,
                .format  = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};

    Texture2D texture = LoadTextureFromImage(image);
    SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
    UnloadImage(image);
    return texture;
}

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
        isHovered = CheckCollisionPointRec(event.pos, hitRect) || CheckCollisionPointCircle(event.pos, handleCenter, handleRadius);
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

    if (isHovered)
    {
        Rectangle fillRectOutline{fillRect.x - 1.0f, fillRect.y - 1.0f, fillRect.width + 2.0f, fillRect.height + 2.0f};
        DrawRectangleRoundedLinesEx(fillRectOutline, 1.0f, 4, 4.0f, hoveredColor);
    }

    handleCenter = {bounds.x + fillRect.width, bounds.y + bounds.height * 0.5f};
    DrawCircleV(handleCenter, handleRadius, handleColor);

    if (isHovered) { DrawRing(handleCenter, (handleRadius * 1.25f) - 2.0f, (handleRadius * 1.25f) + 2.0f, 0.0f, 360.0f, 32, hoveredColor); }
}

// ---------- LABEL ----------

Label::~Label() { UnloadFont(font); }

void Label::draw() { DrawTextEx(font, text.c_str(), Vector2{bounds.x, bounds.y}, font.baseSize, 1.0f, textColor); }

// ---------- ICON BUTTON ----------

template <std::size_t Count> IconButton<Count>::~IconButton()
{
    for (const auto &icon : icons) { UnloadTexture(icon); }
}

template <std::size_t Count> bool IconButton<Count>::isClicked(const MouseEvent &event)
{
    const Vector2 center{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
    isHovered = CheckCollisionPointCircle(event.pos, center, bounds.width * 0.75f);
    return isHovered && event.pressed;
}

template <std::size_t Count> void IconButton<Count>::draw()
{
    const Vector2 center{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
    DrawCircleV(center, bounds.width * 0.75f, backgroundColor);

    const Rectangle src{0, 0, static_cast<float>(icons[iconIndex].width), static_cast<float>(icons[iconIndex].height)};
    DrawTexturePro(icons[iconIndex], src, bounds, {0.0f, 0.0f}, 0.0f, iconColor);

    if (isHovered) { DrawRing(center, (bounds.width * 0.85f) - 2.0f, (bounds.width * 0.85f) + 2.0f, 0.0f, 360.0f, 32, hoveredColor); }
}

template struct IconButton<2>;
template struct IconButton<4>;
}