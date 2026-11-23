#include "mediaplayerpage.hpp"
#include "resources/fonts/robotobold.hpp"
#include "resources/fonts/robotoregular.hpp"
#include "resources/icons/icons.hpp"

#include "rlgl.h"

#include <vector>

namespace Rayplayer
{
namespace
{
namespace Colors
{
constexpr Color Accent{168, 85, 247, 255};
constexpr Color Background{128, 128, 128, 128};
constexpr Color White{255, 255, 255, 255};
}

namespace PageConstants
{
constexpr float TopBarHeight{32.0f};
constexpr float BottomBarHeight{128.0f};
constexpr float ProgressHeight{8.0f};
constexpr float Margin{16.0f};
constexpr float ControlSpacing{24.0f};
constexpr float VolumeSliderWidth{60.0f};

constexpr float PlayBtnIconSize{48.0f};
constexpr float IconSize{PlayBtnIconSize * 0.6f};

constexpr float MediaTitleFontSize{40.0f};
constexpr float ProgressFontSize{28.0f};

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
    using namespace Colors;
    using namespace PageConstants;

    m_mediaPlayer.init();
    SetTextureFilter(m_mediaPlayer.texture().texture, TEXTURE_FILTER_BILINEAR);

    // Top Bar
    m_mediaTitleLbl.font      = loadFontRes(fonts::RobotoBold, fonts::RobotoBoldLen, MediaTitleFontSize);
    m_mediaTitleLbl.textColor = White;
    m_mediaTitleLbl.text      = "[No Media Loaded]";

    // Bottom Bar
    m_progressLbl.font            = loadFontRes(fonts::RobotoRegular, fonts::RobotoRegularLen, ProgressFontSize);
    m_progressLbl.textColor       = White;
    m_progressLbl.text            = "0:00";

    m_durationLbl.font            = loadFontRes(fonts::RobotoRegular, fonts::RobotoRegularLen, ProgressFontSize);
    m_durationLbl.textColor       = White;
    m_durationLbl.text            = "0:00";

    m_progressSlider.handleColor  = White;
    m_progressSlider.fillColor    = White;
    m_progressSlider.trackColor   = Background;
    m_progressSlider.hoveredColor = Accent;
    m_progressSlider.handleRadius = 12.0f;

    m_playBtn.icons               = {loadIconRes(icons::Pause, PlayBtnIconSize, PlayBtnIconSize),
                                     loadIconRes(icons::Play, PlayBtnIconSize, PlayBtnIconSize)};
    m_playBtn.iconIndex           = 1;
    m_playBtn.iconSize            = PlayBtnIconSize;
    m_playBtn.iconColor           = White;
    m_playBtn.backgroundColor     = Background;
    m_playBtn.hoveredColor        = Accent;

    m_volumeBtn.icons             = {loadIconRes(icons::Volume, IconSize, IconSize), loadIconRes(icons::VolumeHigh, IconSize, IconSize),
                                     loadIconRes(icons::VolumeLow, IconSize, IconSize), loadIconRes(icons::VolumeMute, IconSize, IconSize)};
    m_volumeBtn.iconIndex         = 1;
    m_volumeBtn.iconSize          = IconSize;
    m_volumeBtn.iconColor         = White;
    m_volumeBtn.backgroundColor   = Background;
    m_volumeBtn.hoveredColor      = Accent;

    // m_volumeSlider.handleColor    = Color{255, 255, 255, 255};
    // m_volumeSlider.fillColor      = Color{255, 255, 255, 255};
    // m_volumeSlider.trackColor     = Color{255, 255, 255, 60};
    // m_volumeSlider.handleRadius   = 7.0f;

    m_fullscreenBtn.icons           = {loadIconRes(icons::Compress, IconSize, IconSize), loadIconRes(icons::Expand, IconSize, IconSize)};
    m_fullscreenBtn.iconIndex       = 1;
    m_fullscreenBtn.iconSize        = IconSize;
    m_fullscreenBtn.iconColor       = White;
    m_fullscreenBtn.backgroundColor = Background;
    m_fullscreenBtn.hoveredColor    = Accent;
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
        handleDuration();
        handleProgress();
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

    if (m_shouldHideControls) { return; }

    // Top Bar
    m_mediaTitleLbl.draw();

    // Bottom Bar
    m_durationLbl.draw();
    m_progressLbl.draw();
    m_progressSlider.draw();
    m_playBtn.draw();
    m_volumeBtn.draw();
    // m_volumeSlider.draw();
    m_fullscreenBtn.draw();
}

void MediaPlayerPage::computeLayout()
{
    using namespace PageConstants;

    const float screenW = static_cast<float>(GetScreenWidth());
    const float screenH = static_cast<float>(GetScreenHeight());

    // Top Bar
    m_mediaTitleLbl.bounds = Rectangle{Margin, TopBarHeight, 0.0f, 0.0f};

    // Bottom Bar
    const float bottomBarY = screenH - BottomBarHeight;
    auto controlsY         = [bottomBarY](float iconSize) {
        return bottomBarY + ProgressHeight + (BottomBarHeight - ProgressHeight - iconSize) * 0.5f;
    };

    Vector2 labelSize    = MeasureTextEx(m_progressLbl.font, m_progressLbl.text.c_str(), m_progressLbl.font.baseSize, 1.0f);
    m_progressLbl.bounds = Rectangle{Margin, bottomBarY - labelSize.y - m_progressSlider.handleRadius, 0.0f, 0.0f};

    labelSize            = MeasureTextEx(m_durationLbl.font, m_durationLbl.text.c_str(), m_durationLbl.font.baseSize, 1.0f);
    m_durationLbl.bounds = Rectangle{screenW - Margin - labelSize.x, bottomBarY - labelSize.y - m_progressSlider.handleRadius, 0.0f, 0.0f};

    m_progressSlider.bounds = Rectangle{Margin, bottomBarY, screenW - Margin * 2.0f, ProgressHeight};

    m_playBtn.bounds =
        Rectangle{(screenW - m_playBtn.iconSize) * 0.5f, controlsY(m_playBtn.iconSize), m_playBtn.iconSize, m_playBtn.iconSize};

    m_volumeBtn.bounds     = Rectangle{screenW - Margin - m_fullscreenBtn.iconSize - m_volumeBtn.iconSize - ControlSpacing,
                                       controlsY(m_volumeBtn.iconSize), m_volumeBtn.iconSize, m_volumeBtn.iconSize};

    m_fullscreenBtn.bounds = Rectangle{screenW - Margin - m_fullscreenBtn.iconSize, controlsY(m_fullscreenBtn.iconSize),
                                       m_fullscreenBtn.iconSize, m_fullscreenBtn.iconSize};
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

void MediaPlayerPage::handleDuration()
{
    auto totalDurationSecs = static_cast<int64_t>(m_mediaPlayer.duration());
    auto durationHours     = static_cast<int64_t>(totalDurationSecs / 3600);
    auto durationMins      = static_cast<int64_t>((totalDurationSecs % 3600) / 60);
    auto durationSecs      = static_cast<int64_t>(totalDurationSecs % 60);

    m_durationLbl.text     = durationHours != 0 ? std::format("{:02}:{:02}:{:02}", durationHours, durationMins, durationSecs)
                                                : std::format("{:02}:{:02}", durationMins, durationSecs);
}

void MediaPlayerPage::handleProgress()
{
    auto totalCurrentTimeSecs = static_cast<int64_t>(m_mediaPlayer.currentTime());
    auto currentTimeHours     = static_cast<int64_t>(totalCurrentTimeSecs / 3600);
    auto currentTimeMins      = static_cast<int64_t>((totalCurrentTimeSecs % 3600) / 60);
    auto currentTimeSecs      = static_cast<int64_t>(totalCurrentTimeSecs % 60);

    m_progressLbl.text        = currentTimeHours != 0 ? std::format("{:02}:{:02}:{:02}", currentTimeHours, currentTimeMins, currentTimeSecs)
                                                      : std::format("{:02}:{:02}", currentTimeMins, currentTimeSecs);
}
}