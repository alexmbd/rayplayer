#pragma once

#include "raylib.h"

#include <cstdint>
#include <string>

namespace Rayplayer
{
namespace MediaPlayer
{
void init();
void update();
void shutdown();

[[nodiscard]] bool isReady();
[[nodiscard]] Texture2D texture();

void loadMedia(const char *file);
void play();
void pause();
void seek(double seconds, bool isAbsolute = false);
void volume(double value, bool isAbsolute = false);
void mute();
void unmute();

// ---------- PROPERTIES ----------

[[nodiscard]] double duration();
[[nodiscard]] double currentTime();
[[nodiscard]] double cacheTime();
[[nodiscard]] double volume();

[[nodiscard]] int64_t videoWidth();
[[nodiscard]] int64_t videoHeight();
[[nodiscard]] int64_t frameDropCount();

[[nodiscard]] const std::string &title();
[[nodiscard]] const std::string &filename();
[[nodiscard]] const std::string &videoCodec();
[[nodiscard]] const std::string &hwdec();
[[nodiscard]] const std::string &vo();
[[nodiscard]] const std::string &ao();

[[nodiscard]] bool isMuted();
[[nodiscard]] bool isPaused();
[[nodiscard]] bool isPausedForCache();
[[nodiscard]] bool hasReachedEnd();
[[nodiscard]] bool hasMedia();
}
}