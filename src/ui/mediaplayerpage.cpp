#include "mediaplayerpage.hpp"

#include "rlgl.h"

#include <vector>

namespace Rayplayer
{
namespace
{
namespace PageConstants
{
constexpr float TopBarHeight{32.0f};
constexpr float BottomBarHeight{64.0f};
constexpr float ProgressHeight{4.0f};
constexpr float Margin{16.0f};
constexpr float ControlSpacing{16.0f};
constexpr float VolumeSliderWidth{60.0f};

constexpr float IconSize{32.0f};
constexpr float IconButtonPadding{8.0f};

constexpr float MediaTitleFontSize{28.0f};
constexpr float ProgressFontSize{20.0f};

constexpr float IdleTimeoutSeconds{2.0f};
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

MediaPlayerPage::MediaPlayerPage()
{
    m_mediaPlayer.init();
    SetTextureFilter(m_mediaPlayer.texture().texture, TEXTURE_FILTER_BILINEAR);

    // Top Bar
    m_mediaTitleLbl.font      = loadFont("resources/fonts/Roboto/static/Roboto-Bold.ttf", PageConstants::MediaTitleFontSize);
    m_mediaTitleLbl.textColor = Color{255, 255, 255, 255};
    m_mediaTitleLbl.text      = "[No Media Loaded]";

    // Bottom Bar
    m_progressSlider.handleColor  = Color{255, 0, 0, 255};
    m_progressSlider.fillColor    = Color{255, 0, 0, 255};
    m_progressSlider.trackColor   = Color{255, 255, 255, 60};
    m_progressSlider.handleRadius = 7.0f;

    m_playBtn.icons               = {loadIcon("resources/icons/32x32/pause.png"), loadIcon("resources/icons/32x32/play.png")};
    m_playBtn.iconIndex           = 1;
    m_playBtn.iconSize            = PageConstants::IconSize;

    m_volumeBtn.icons             = {loadIcon("resources/icons/32x32/volume.png"), loadIcon("resources/icons/32x32/volumehigh.png"),
                                     loadIcon("resources/icons/32x32/volumelow.png"), loadIcon("resources/icons/32x32/volumemute.png")};
    m_volumeBtn.iconIndex         = 1;
    m_volumeBtn.iconSize          = PageConstants::IconSize;

    m_volumeSlider.handleColor    = Color{255, 255, 255, 255};
    m_volumeSlider.fillColor      = Color{255, 255, 255, 255};
    m_volumeSlider.trackColor     = Color{255, 255, 255, 60};
    m_volumeSlider.handleRadius   = 7.0f;

    m_progressLbl.font            = loadFont("resources/fonts/Roboto/static/Roboto-Regular.ttf", PageConstants::ProgressFontSize);
    m_progressLbl.textColor       = Color{255, 255, 255, 255};
    m_progressLbl.text            = "0:00 / 0:00";

    m_fullscreenBtn.icons         = {loadIcon("resources/icons/32x32/compress.png"), loadIcon("resources/icons/32x32/expand.png")};
    m_fullscreenBtn.iconIndex     = 1;
    m_fullscreenBtn.iconSize      = PageConstants::IconSize;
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
        m_playBtn.iconIndex = 0;
    }

    if (m_mediaPlayer.hasMedia())
    {
        // Mouse Events
        const Vector2 mouseDelta = GetMouseDelta();
        if (m_lastMouseMovedSecs != 0.0)
        {
            if ((mouseDelta.x == 0.0f) && (mouseDelta.y == 0.0f))
            {
                const float secondsElapsed = GetTime() - m_lastMouseMovedSecs;
                if (secondsElapsed >= PageConstants::IdleTimeoutSeconds) { m_shouldHideControls = true; }
            }
            else
            {
                m_lastMouseMovedSecs = 0.0;
                m_shouldHideControls = false;
            }
        }
        else
        {
            if ((mouseDelta.x == 0.0f) && (mouseDelta.y == 0.0f)) { m_lastMouseMovedSecs = GetTime(); }
        }

        if (m_shouldHideControls) { HideCursor(); }
        else
        {
            ShowCursor();
        }

        const auto mouseEvent  = MouseEvent{MOUSE_BUTTON_LEFT};
        m_progressSlider.value = m_mediaPlayer.currentTime() / (m_mediaPlayer.duration() == 0.0 ? 1.0 : m_mediaPlayer.duration());
        if (m_progressSlider.isDragged(mouseEvent)) { m_mediaPlayer.seek(m_progressSlider.value * m_mediaPlayer.duration(), true); }

        if (m_playBtn.isClicked(mouseEvent)) { m_mediaPlayer.isPaused() ? m_mediaPlayer.play() : m_mediaPlayer.pause(); }
        if (m_volumeBtn.isClicked(mouseEvent)) { m_mediaPlayer.isMuted() ? m_mediaPlayer.unmute() : m_mediaPlayer.mute(); }

        m_volumeSlider.value = m_mediaPlayer.volume() / 100.0;
        if (m_volumeSlider.isDragged(mouseEvent)) { m_mediaPlayer.volume(m_volumeSlider.value * 100.0, true); }

        if (m_fullscreenBtn.isClicked(mouseEvent)) { ToggleBorderlessWindowed(); }

        const float screenW = static_cast<float>(GetScreenWidth());
        const float screenH = static_cast<float>(GetScreenHeight());
        const Rectangle clickableArea{0.0f, PageConstants::TopBarHeight * 2.0f, screenW,
                                      screenH - (PageConstants::TopBarHeight * 2.0f) - (PageConstants::BottomBarHeight * 1.25f)};
        if (mouseEvent.pressed && CheckCollisionPointRec(mouseEvent.pos, clickableArea))
        {
            m_mediaPlayer.isPaused() ? m_mediaPlayer.play() : m_mediaPlayer.pause();
        }

        // Keyboard Events
        if (IsKeyPressed(KEY_SPACE)) { m_mediaPlayer.isPaused() ? m_mediaPlayer.play() : m_mediaPlayer.pause(); }
        else if (IsKeyPressed(KEY_LEFT)) { m_mediaPlayer.seek(-5.0); }
        else if (IsKeyPressed(KEY_RIGHT)) { m_mediaPlayer.seek(5.0); }
        else if (IsKeyPressed(KEY_UP)) { m_mediaPlayer.volume(5.0); }
        else if (IsKeyPressed(KEY_DOWN)) { m_mediaPlayer.volume(-5.0); }
        else if (IsKeyPressed(KEY_F)) { ToggleBorderlessWindowed(); }
    }

    m_mediaPlayer.update();
    computeLayout();

    if (m_mediaPlayer.hasMedia())
    {
        // Top Bar
        m_mediaTitleLbl.text = m_mediaPlayer.title();

        // Bottom Bar
        handlePlayPause();
        handleFullscreen();
        handleVolume();
        handleProgress();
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

    if (m_shouldHideControls) { return; }

    // Top Bar
    m_mediaTitleLbl.draw();

    // Bottom Bar
    m_progressSlider.draw();
    m_playBtn.draw();
    m_volumeBtn.draw();
    m_volumeSlider.draw();
    m_progressLbl.draw();
    m_fullscreenBtn.draw();
}

void MediaPlayerPage::computeLayout()
{
    const float screenW = static_cast<float>(GetScreenWidth());
    const float screenH = static_cast<float>(GetScreenHeight());

    // Top Bar
    m_mediaTitleLbl.bounds = Rectangle{PageConstants::Margin, PageConstants::TopBarHeight, 0.0f, 0.0f};

    // Bottom Bar
    const float bottomBarY  = screenH - PageConstants::BottomBarHeight;
    const float controlsY   = bottomBarY + PageConstants::ProgressHeight + 8.0f;

    m_progressSlider.bounds = Rectangle{PageConstants::Margin, bottomBarY - PageConstants::ProgressHeight * 0.5f,
                                        screenW - PageConstants::Margin * 2.0f, PageConstants::ProgressHeight};

    float x                 = PageConstants::Margin;
    m_playBtn.bounds        = Rectangle{x, controlsY, m_playBtn.iconSize + PageConstants::IconButtonPadding,
                                        m_playBtn.iconSize + PageConstants::IconButtonPadding};
    x += m_playBtn.iconSize + PageConstants::IconButtonPadding + PageConstants::ControlSpacing;

    m_volumeBtn.bounds = Rectangle{x, controlsY, m_volumeBtn.iconSize + PageConstants::IconButtonPadding,
                                   m_volumeBtn.iconSize + PageConstants::IconButtonPadding};
    x += m_volumeBtn.iconSize + PageConstants::IconButtonPadding + PageConstants::ControlSpacing - 4.0f;

    m_volumeSlider.bounds = Rectangle{x, controlsY + (m_volumeBtn.iconSize + PageConstants::IconButtonPadding) * 0.45f,
                                      PageConstants::VolumeSliderWidth, PageConstants::ProgressHeight};
    x += m_volumeSlider.bounds.width + PageConstants::IconButtonPadding + PageConstants::ControlSpacing + 4.0f;

    m_progressLbl.bounds = Rectangle{x, controlsY + (m_volumeBtn.iconSize + PageConstants::IconButtonPadding) * 0.3f, 0.0f, 0.0f};

    m_fullscreenBtn.bounds =
        Rectangle{screenW - PageConstants::Margin - m_fullscreenBtn.iconSize - PageConstants::IconButtonPadding, controlsY,
                  m_fullscreenBtn.iconSize + PageConstants::IconButtonPadding, m_fullscreenBtn.iconSize + PageConstants::IconButtonPadding};
}

void MediaPlayerPage::handlePlayPause() { m_playBtn.iconIndex = m_mediaPlayer.isPaused() ? 1 : 0; }

void MediaPlayerPage::handleFullscreen() { m_fullscreenBtn.iconIndex = IsWindowState(FLAG_WINDOW_UNDECORATED) ? 0 : 1; }

void MediaPlayerPage::handleVolume()
{
    if (m_mediaPlayer.isMuted() || m_mediaPlayer.volume() == 0.0)
    {
        m_volumeBtn.iconIndex = 3;
        return;
    }

    double value = m_mediaPlayer.volume();
    if (value > 65.0) { m_volumeBtn.iconIndex = 1; }
    else if ((value <= 65.0) && (value > 30.0)) { m_volumeBtn.iconIndex = 0; }
    else
    {
        m_volumeBtn.iconIndex = 2;
    }
}

void MediaPlayerPage::handleProgress()
{
    auto totalCurrentTimeSecs = static_cast<int64_t>(m_mediaPlayer.currentTime());
    auto currentTimeHours     = static_cast<int64_t>(totalCurrentTimeSecs / 3600);
    auto currentTimeMins      = static_cast<int64_t>((totalCurrentTimeSecs % 3600) / 60);
    auto currentTimeSecs      = static_cast<int64_t>(totalCurrentTimeSecs % 60);

    auto totalDurationSecs    = static_cast<int64_t>(m_mediaPlayer.duration());
    auto durationHours        = static_cast<int64_t>(totalDurationSecs / 3600);
    auto durationMins         = static_cast<int64_t>((totalDurationSecs % 3600) / 60);
    auto durationSecs         = static_cast<int64_t>(totalDurationSecs % 60);

    m_progressLbl.text =
        std::format("{} / {}",
                    currentTimeHours != 0 ? std::format("{:02}:{:02}:{:02}", currentTimeHours, currentTimeMins, currentTimeSecs)
                                          : std::format("{:02}:{:02}", currentTimeMins, currentTimeSecs),
                    durationHours != 0 ? std::format("{:02}:{:02}:{:02}", durationHours, durationMins, durationSecs)
                                       : std::format("{:02}:{:02}", durationMins, durationSecs));
}
}