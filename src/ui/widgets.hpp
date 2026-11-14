#pragma once

#include "raylib.h"

#include <array>
#include <string>

namespace Rayplayer
{
// ---------- MOUSE EVENT ----------

struct MouseEvent
{
    Vector2 pos{};
    bool pressed{false};
    bool down{false};
    bool released{false};

    MouseEvent() = default;
    MouseEvent(MouseButton button);
};

// ---------- ICON BUTTON ----------

template <std::size_t Count> struct IconButton
{
    std::array<Texture2D, Count> icons;
    std::size_t iconIndex{};
    Rectangle bounds{};
    float iconSize{};
    bool isHovered{false};

    IconButton() = default;
    ~IconButton()
    {
        for (const auto &icon : icons) { UnloadTexture(icon); }
    }

    IconButton(IconButton &&other) noexcept            = delete;
    IconButton &operator=(IconButton &&other) noexcept = delete;
    IconButton(const IconButton &)                     = delete;
    IconButton &operator=(const IconButton &)          = delete;

    [[nodiscard]] bool isClicked(const MouseEvent &event)
    {
        isHovered = CheckCollisionPointRec(event.pos, bounds);
        return isHovered && event.pressed;
    }

    void draw()
    {
        if (isHovered)
        {
            const Vector2 center{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
            DrawCircleV(center, bounds.width * 0.5f, Color{255, 255, 255, 40});
        }

        const Rectangle iconRect{bounds.x + (bounds.width - iconSize) * 0.5f, bounds.y + (bounds.height - iconSize) * 0.5f, iconSize,
                                 iconSize};
        const Rectangle src{0, 0, static_cast<float>(icons[iconIndex].width), static_cast<float>(icons[iconIndex].height)};
        DrawTexturePro(icons[iconIndex], src, iconRect, {0.0f, 0.0f}, 0.0f, Color{255, 255, 255, 255});
    }
};

inline Texture2D loadIcon(const char *filename)
{
    Texture2D texture = LoadTexture(filename);
    SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
    return texture;
}

// ---------- SLIDER ----------

struct Slider
{
    double value{};

    Rectangle bounds{};

    Color handleColor{};
    Color fillColor{};
    Color trackColor{};

    Vector2 handleCenter{};
    float handleRadius{};

    bool isDragging{false};

    Slider()                                   = default;
    ~Slider()                                  = default;

    Slider(Slider &&other) noexcept            = delete;
    Slider &operator=(Slider &&other) noexcept = delete;
    Slider(const Slider &)                     = delete;
    Slider &operator=(const Slider &)          = delete;

    [[nodiscard]] bool isDragged(const MouseEvent &event);
    void draw();
};

// ---------- LABEL ----------

struct Label
{
    Font font{};
    std::string text{};
    Color textColor{};
    Rectangle bounds{};

    Label() = default;
    ~Label();

    Label(Label &&other) noexcept            = delete;
    Label &operator=(Label &&other) noexcept = delete;
    Label(const Label &)                     = delete;
    Label &operator=(const Label &)          = delete;

    void draw();
};

inline Font loadFont(const char *filename, int fontSize) { return LoadFontEx(filename, fontSize, nullptr, 0); }
}