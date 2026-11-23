#pragma once

#include "raylib.h"

#include <array>
#include <cstdint>
#include <string>

namespace Rayplayer
{
Font loadFontRes(const unsigned char *font, int32_t dataSize, int32_t fontSize);
Texture2D loadIconRes(const char *icon, int32_t width, int32_t height);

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

// ---------- SLIDER ----------

struct Slider
{
    double value{};

    Rectangle bounds{};

    Color handleColor{};
    Color fillColor{};
    Color trackColor{};
    Color hoveredColor{};

    Vector2 handleCenter{};
    float handleRadius{};

    bool isDragging{false};
    bool isHovered{false};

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

// ---------- ICON BUTTON ----------

template <std::size_t Count> struct IconButton
{
    std::array<Texture2D, Count> icons;
    Rectangle bounds{};
    std::size_t iconIndex{};
    float iconSize{};

    Color iconColor{}; // NOTE: This assumes that the svg is a solid white icon
    Color backgroundColor{};
    Color hoveredColor{};

    bool isHovered{false};

    IconButton() = default;
    ~IconButton();

    IconButton(IconButton &&other) noexcept            = delete;
    IconButton &operator=(IconButton &&other) noexcept = delete;
    IconButton(const IconButton &)                     = delete;
    IconButton &operator=(const IconButton &)          = delete;

    [[nodiscard]] bool isClicked(const MouseEvent &event);
    void draw();
};

extern template struct IconButton<2>;
extern template struct IconButton<4>;
}