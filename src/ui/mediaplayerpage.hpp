#pragma once

#include "mediaplayer/mediaplayer.hpp"
#include "page.hpp"
#include "widgets.hpp"

namespace Rayplayer
{
class MediaPlayerPage final : public Page
{
  public:
    MediaPlayerPage();
    ~MediaPlayerPage() override                                  = default;

    MediaPlayerPage(MediaPlayerPage &&other) noexcept            = delete;
    MediaPlayerPage &operator=(MediaPlayerPage &&other) noexcept = delete;

    MediaPlayerPage(const MediaPlayerPage &)                     = delete;
    MediaPlayerPage &operator=(const MediaPlayerPage &)          = delete;

    void update() override;
    void draw() override;

  private:
    MediaPlayer m_mediaPlayer;

    Label m_mediaTitleLbl;

    Label m_progressLbl;
    Label m_durationLbl;
    Slider m_progressSlider;
    IconButton<2> m_playBtn;
    IconButton<4> m_volumeBtn;
    Slider m_volumeSlider;
    IconButton<2> m_fullscreenBtn;

    double m_lastMouseMovedSecs{};
    bool m_shouldHideControls{false};

    void computeLayout();

    void handlePlayPause();
    void handleFullscreen();
    void handleVolume();
    void handleDuration();
    void handleProgress();
};
}