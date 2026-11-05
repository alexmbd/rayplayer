#include "mediaplayerpage.hpp"

#include "rlgl.h"

#include <vector>

namespace Rayplayer
{
namespace
{
namespace Colors
{
constexpr Color GradientTop{0, 0, 0, 170};
constexpr Color GradientBottom{0, 0, 0, 190};

constexpr Color ProgressPlayed{255, 0, 0, 255};
constexpr Color ProgressBuffered{255, 255, 255, 100};
constexpr Color ProgressBase{255, 255, 255, 60};
constexpr Color ScrubberHandle{255, 0, 0, 255};

constexpr Color TextPrimary{255, 255, 255, 255};
constexpr Color TextSecondary{255, 255, 255, 180};
}

namespace PageConstants
{
constexpr float TopBarHeight{64.0f};
constexpr float BottomBarHeight{64.0f};
constexpr float ProgressHeight{4.0f};
constexpr float ProgressHitBoxPadding{8.0f};
constexpr float Margin{16.0f};
constexpr float ControlSpacing{16.0f};
constexpr float VolumeSliderWidth{60.0f};

constexpr float IconSize{32.0f};
constexpr float IconButtonPadding{8.0f};

constexpr float IdleTimeoutSeconds{3.0f};
constexpr float FadeSpeed{8.0f};
constexpr float MouseMoveThreshold{1.0f};
}

Rectangle letterboxedDst(int videoW, int videoH, int winW, int winH)
{
    float videoAspect = static_cast<float>(videoW) / videoH;
    float winAspect   = static_cast<float>(winW) / winH;

    float dstW        = 0.0f;
    float dstH        = 0.0f;
    if (winAspect > videoAspect)
    {
        dstH = static_cast<float>(winH);
        dstW = dstH * videoAspect;
    }
    else
    {
        dstW = static_cast<float>(winW);
        dstH = dstW / videoAspect;
    }

    float x = (winW - dstW) * 0.5f;
    float y = (winH - dstH) * 0.5f;
    return Rectangle{x, y, dstW, dstH};
}
}

MediaPlayerPage::MediaPlayerPage(Font *font)
{
    m_font = font;
    m_mediaPlayer.init();
    SetTextureFilter(m_mediaPlayer.texture().texture, TEXTURE_FILTER_BILINEAR);

    m_textures["pause"]      = LoadTexture("resources/icons/32x32/pause.png");
    m_textures["play"]       = LoadTexture("resources/icons/32x32/play.png");
    m_textures["volume"]     = LoadTexture("resources/icons/32x32/volume.png");
    m_textures["volumehigh"] = LoadTexture("resources/icons/32x32/volumehigh.png");
    m_textures["volumelow"]  = LoadTexture("resources/icons/32x32/volumelow.png");
    m_textures["volumemute"] = LoadTexture("resources/icons/32x32/volumemute.png");
    m_textures["compress"]   = LoadTexture("resources/icons/32x32/compress.png");
    m_textures["expand"]     = LoadTexture("resources/icons/32x32/expand.png");
    for (const auto &[_, texture] : m_textures) { SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR); }

    m_progressSlider.trackColor(Colors::ProgressBase);
    m_progressSlider.fillColor(Colors::ProgressPlayed);
    m_progressSlider.handleColor(Colors::ScrubberHandle);

    m_playBtn.icon(std::addressof(m_textures["play"]));
    m_playBtn.iconSize(PageConstants::IconSize);

    m_volumeBtn.icon(std::addressof(m_textures["volumehigh"]));
    m_volumeBtn.iconSize(PageConstants::IconSize);

    m_volumeSlider.trackColor(Colors::ProgressBase);

    m_fullscreenBtn.icon(std::addressof(m_textures["expand"]));
    m_fullscreenBtn.iconSize(PageConstants::IconSize);
}

MediaPlayerPage::~MediaPlayerPage()
{
    for (const auto &[_, texture] : m_textures) { UnloadTexture(texture); }
}

void MediaPlayerPage::update()
{
    if (IsFileDropped())
    {
        FilePathList droppedFiles = LoadDroppedFiles();
        std::vector<std::string> droppedFilePaths;
        for (uint32_t i = 0; i < droppedFiles.count; i++) { droppedFilePaths.push_back(droppedFiles.paths[i]); }
        UnloadDroppedFiles(droppedFiles);
        if (droppedFilePaths.size() >= 1) { m_mediaPlayer.loadMedia(droppedFilePaths[0].c_str()); }
        m_playBtn.icon(std::addressof(m_textures["pause"]));
    }

    if (m_mediaPlayer.hasMedia())
    {
        // Keyboard Events
        if (IsKeyPressed(KEY_SPACE)) { m_mediaPlayer.isPaused() ? m_mediaPlayer.play() : m_mediaPlayer.pause(); }
        else if (IsKeyPressed(KEY_LEFT)) { m_mediaPlayer.seek(-5.0); }
        else if (IsKeyPressed(KEY_RIGHT)) { m_mediaPlayer.seek(5.0); }
        else if (IsKeyPressed(KEY_UP)) { m_mediaPlayer.volume(5.0); }
        else if (IsKeyPressed(KEY_DOWN)) { m_mediaPlayer.volume(-5.0); }
        else if (IsKeyPressed(KEY_F)) { ToggleBorderlessWindowed(); }

        // Mouse Events
        auto mouseEvent = MouseEvent{MOUSE_BUTTON_LEFT};
        m_progressSlider.value(m_mediaPlayer.currentTime() / (m_mediaPlayer.duration() == 0.0 ? 1.0 : m_mediaPlayer.duration()));
        if (m_progressSlider.isDragged(mouseEvent)) { m_mediaPlayer.seek(m_progressSlider.value() * m_mediaPlayer.duration(), true); }

        if (m_playBtn.isClicked(mouseEvent)) { m_mediaPlayer.isPaused() ? m_mediaPlayer.play() : m_mediaPlayer.pause(); }
        if (m_volumeBtn.isClicked(mouseEvent)) { m_mediaPlayer.isMuted() ? m_mediaPlayer.unmute() : m_mediaPlayer.mute(); }

        m_volumeSlider.value(m_mediaPlayer.volume() / 100.0);
        if (m_volumeSlider.isDragged(mouseEvent)) { m_mediaPlayer.volume(m_volumeSlider.value() * 100.0, true); }

        if (m_fullscreenBtn.isClicked(mouseEvent)) { ToggleBorderlessWindowed(); }
    }

    m_mediaPlayer.update();
    computeLayout();

    if (m_mediaPlayer.hasMedia())
    {
        handlePlayPause();
        handleFullscreen();
        handleVolume();
    }

    if (!IsWindowFocused() && IsWindowState(FLAG_WINDOW_UNDECORATED)) { MinimizeWindow(); }
}

void MediaPlayerPage::draw()
{
    ClearBackground(BLACK);

    if (m_mediaPlayer.isReady())
    {
        const RenderTexture2D &target = m_mediaPlayer.texture();
        Rectangle src{0, 0, static_cast<float>(target.texture.width), -static_cast<float>(target.texture.height)};
        Rectangle dst = letterboxedDst(m_mediaPlayer.videoWidth(), m_mediaPlayer.videoHeight(), GetScreenWidth(), GetScreenHeight());

        rlDisableColorBlend();
        DrawTexturePro(target.texture, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
        rlEnableColorBlend();
    }

    m_progressSlider.draw();
    m_playBtn.draw();
    m_volumeBtn.draw();
    m_volumeSlider.draw();
    m_fullscreenBtn.draw();
}

void MediaPlayerPage::computeLayout()
{
    const float screenW    = static_cast<float>(GetScreenWidth());
    const float screenH    = static_cast<float>(GetScreenHeight());

    const float bottomBarY = screenH - PageConstants::BottomBarHeight;
    const float controlsY  = bottomBarY + PageConstants::ProgressHeight + 8.0f;

    m_progressSlider.bounds(Rectangle{PageConstants::Margin, bottomBarY - PageConstants::ProgressHeight * 0.5f,
                                      screenW - PageConstants::Margin * 2.0f, PageConstants::ProgressHeight});

    float x = PageConstants::Margin;
    m_playBtn.bounds(Rectangle{x, controlsY, m_playBtn.iconSize() + PageConstants::IconButtonPadding,
                               m_playBtn.iconSize() + PageConstants::IconButtonPadding});
    x += m_playBtn.iconSize() + PageConstants::IconButtonPadding + PageConstants::ControlSpacing;

    m_volumeBtn.bounds(Rectangle{x, controlsY, m_volumeBtn.iconSize() + PageConstants::IconButtonPadding,
                                 m_volumeBtn.iconSize() + PageConstants::IconButtonPadding});
    x += m_volumeBtn.iconSize() + PageConstants::IconButtonPadding + PageConstants::ControlSpacing - 4.0f;

    m_volumeSlider.bounds(Rectangle{x, controlsY + (m_volumeBtn.iconSize() + PageConstants::IconButtonPadding) * 0.45f,
                                    PageConstants::VolumeSliderWidth, PageConstants::ProgressHeight});

    m_fullscreenBtn.bounds(Rectangle{screenW - PageConstants::Margin - m_fullscreenBtn.iconSize() - PageConstants::IconButtonPadding,
                                     controlsY, m_fullscreenBtn.iconSize() + PageConstants::IconButtonPadding,
                                     m_fullscreenBtn.iconSize() + PageConstants::IconButtonPadding});
}

void MediaPlayerPage::handlePlayPause()
{ m_mediaPlayer.isPaused() ? m_playBtn.icon(std::addressof(m_textures["play"])) : m_playBtn.icon(std::addressof(m_textures["pause"])); }

void MediaPlayerPage::handleFullscreen()
{
    IsWindowState(FLAG_WINDOW_UNDECORATED) ? m_fullscreenBtn.icon(std::addressof(m_textures["compress"]))
                                           : m_fullscreenBtn.icon(std::addressof(m_textures["expand"]));
}

void MediaPlayerPage::handleVolume()
{
    if (m_mediaPlayer.isMuted() || m_mediaPlayer.volume() == 0.0)
    {
        m_volumeBtn.icon(std::addressof(m_textures["volumemute"]));
        return;
    }

    double value = m_mediaPlayer.volume();
    if (value > 65.0) { m_volumeBtn.icon(std::addressof(m_textures["volumehigh"])); }
    else if ((value <= 65.0) && (value > 30.0)) { m_volumeBtn.icon(std::addressof(m_textures["volume"])); }
    else
    {
        m_volumeBtn.icon(std::addressof(m_textures["volumelow"]));
    }
}
}