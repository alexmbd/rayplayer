#include "mediaplayer.hpp"
#include "context.hpp"
#include "log.hpp"

#include "GLFW/glfw3.h"
#include "mpv/render_gl.h"
#include "rlgl.h"

#include <array>
#include <atomic>
#include <format>
#include <span>
#include <thread>

namespace Rayplayer
{
namespace
{
// ---------- PROPERTIES ----------

namespace Properties
{
namespace details
{
// ---------- OBSERVED PROPERTIES ----------

// NOTE: The order of the declared properties (propType) must match its corresponding enum (PropTypeId)

constexpr std::array propDouble{"duration", "time-pos", "demuxer-cache-time", "volume"};
enum class PropDoubleId : uint8_t
{
    Duration,
    CurrentTime,
    CacheTime,
    Volume
};

constexpr std::array propInt64{"dwidth", "dheight", "frame-drop-count"};
enum class PropInt64Id : uint8_t
{
    VideoWidth,
    VideoHeight,
    FrameDropCount
};

constexpr std::array propString{"media-title", "filename", "video-codec", "hwdec-current", "current-vo", "current-ao"};
enum class PropStringId : uint8_t
{
    Title,
    Filename,
    VideoCodec,
    Hwdec,
    VO,
    AO
};

constexpr std::array propBool{"mute", "pause", "paused-for-cache", "eof-reached"};
enum class PropBoolId : uint8_t
{
    IsMuted,
    IsPaused,
    IsPausedForCache,
    HasReachedEnd
};

std::array<double, propDouble.size()> doubles{};
std::array<int64_t, propInt64.size()> int64s{};
std::array<std::string, propString.size()> strings{};
std::array<bool, propBool.size()> bools{};
}

double get(details::PropDoubleId id) { return details::doubles[static_cast<std::size_t>(id)]; }
int64_t get(details::PropInt64Id id) { return details::int64s[static_cast<std::size_t>(id)]; }
const std::string &get(details::PropStringId id) { return details::strings[static_cast<std::size_t>(id)]; }
bool get(details::PropBoolId id) { return details::bools[static_cast<std::size_t>(id)]; }

void set(uint64_t userdata, const mpv_event_property &prop)
{
    if (userdata == 0) { return; }
    if ((prop.format == MPV_FORMAT_DOUBLE) && (userdata > details::doubles.size())) { return; }
    else if ((prop.format == MPV_FORMAT_INT64) && (userdata > details::int64s.size())) { return; }
    else if ((prop.format == MPV_FORMAT_STRING) && (userdata > details::strings.size())) { return; }
    else if ((prop.format == MPV_FORMAT_FLAG) && (userdata > details::bools.size())) { return; }

    const size_t index = userdata - 1;
    const bool hasData = prop.data != nullptr;

    switch (prop.format)
    {
    case MPV_FORMAT_DOUBLE: details::doubles[index] = hasData ? *static_cast<double *>(prop.data) : 0.0; break;
    case MPV_FORMAT_INT64: details::int64s[index] = hasData ? *static_cast<int64_t *>(prop.data) : 0; break;
    case MPV_FORMAT_FLAG: details::bools[index] = hasData && *static_cast<int32_t *>(prop.data) != 0; break;
    case MPV_FORMAT_STRING: {
        const char *str = hasData ? *static_cast<char **>(prop.data) : nullptr;
        details::strings[index].assign(str ? str : "");
        break;
    }
    default: break;
    }
}

void reset()
{
    for (auto &prop : details::doubles) { prop = 0.0; }
    for (auto &prop : details::int64s) { prop = 0; }
    for (auto &prop : details::bools) { prop = false; }
    for (auto &prop : details::strings) { prop.assign(""); }
}
}

// ---------- MEDIA PLAYER STATE ----------

namespace MediaPlayerState
{
std::thread initThread;
GLFWwindow *sharedGLContext{};
std::atomic<bool> isReady{false};

mpv_handle *mpvHandle{};
mpv_render_context *mpvRenderCtx{};

RenderTexture2D targetTexture{};

std::atomic<bool> mpvRender{true};
std::atomic<bool> mpvEvents{false};

void onMPVRender(void *ctx) { mpvRender.store(true, std::memory_order_relaxed); }
void onMPVEvents(void *data) { mpvEvents.store(true, std::memory_order_relaxed); }

void *getProcAddress(void *ctx, const char *name)
{
    auto proc = rlGetProcAddress(name);
    if (!proc && !context::shouldExit()) { context::requestExit("(getProcAddress) OpenGL procedure address is nullptr"); }
    return proc;
}

void initWorker()
{
    glfwMakeContextCurrent(sharedGLContext);

    mpvHandle = mpv_create();
    if (!mpvHandle)
    {
        context::requestExit("(MediaPlayer::init) Failed to initialize mpv");
        glfwMakeContextCurrent(nullptr);
        return;
    }

    auto setOpt = [](const char *name, const char *value) {
        if (auto err = mpv_set_option_string(mpvHandle, name, value); err < MPV_ERROR_SUCCESS)
        {
            context::requestExit(std::format("(mpv_set_option_string/{}) {}", name, mpv_error_string(err)).c_str());
            return false;
        }
        return true;
    };

    if (!setOpt("vo", "libmpv") || !setOpt("hwdec", "auto") || !setOpt("keep-open", "yes") || !setOpt("vid", "auto"))
    {
        glfwMakeContextCurrent(nullptr);
        return;
    }

    if (auto err = mpv_initialize(mpvHandle); err < MPV_ERROR_SUCCESS)
    {
        context::requestExit(std::format("(mpv_initialize) {}", mpv_error_string(err)).c_str());
        glfwMakeContextCurrent(nullptr);
        return;
    }

    if (auto err = mpv_request_log_messages(mpvHandle, "warn"); err < MPV_ERROR_SUCCESS)
    {
        context::requestExit(std::format("(mpv_request_log_messages) {}", mpv_error_string(err)).c_str());
        glfwMakeContextCurrent(nullptr);
        return;
    }

    mpv_opengl_init_params glInitParams{.get_proc_address = getProcAddress};
    mpv_render_param initParams[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
        {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInitParams},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    if (auto err = mpv_render_context_create(&mpvRenderCtx, mpvHandle, initParams); err < MPV_ERROR_SUCCESS)
    {
        context::requestExit(std::format("(mpv_render_context_create) {}", mpv_error_string(err)).c_str());
        glfwMakeContextCurrent(nullptr);
        return;
    }

    auto observeProp = [](std::span<const char *const> prop, mpv_format format) {
        for (std::size_t i = 0; i < prop.size(); i++)
        {
            if (auto err = mpv_observe_property(mpvHandle, i + 1, prop[i], format); err < MPV_ERROR_SUCCESS)
            {
                context::requestExit(std::format("(mpv_observe_property/{}) {}", prop[i], mpv_error_string(err)).c_str());
                return false;
            }
        }
        return true;
    };

    if (!observeProp(Properties::details::propDouble, MPV_FORMAT_DOUBLE) ||
        !observeProp(Properties::details::propInt64, MPV_FORMAT_INT64) ||
        !observeProp(Properties::details::propString, MPV_FORMAT_STRING) || !observeProp(Properties::details::propBool, MPV_FORMAT_FLAG))
    {
        glfwMakeContextCurrent(nullptr);
        return;
    }

    mpv_render_context_set_update_callback(mpvRenderCtx, onMPVRender, nullptr);
    mpv_set_wakeup_callback(mpvHandle, onMPVEvents, nullptr);

    glFinish();
    glfwMakeContextCurrent(nullptr);

    isReady.store(true, std::memory_order_release);
}

bool handleEventLogMessage(mpv_event *event)
{
    if (context::shouldExit()) { return false; }
    auto *msg = static_cast<mpv_event_log_message *>(event->data);
    if (!msg) { return false; }
    logger::warning("({}) {}", msg->prefix, msg->text);
    return true;
}

bool handleEventVideoReconfig(mpv_event *event)
{
    if (context::shouldExit()) { return false; }
    int64_t width{};
    int64_t height{};
    if (auto err = mpv_get_property(mpvHandle, "dwidth", MPV_FORMAT_INT64, &width); err < MPV_ERROR_SUCCESS)
    {
        logger::warning("(mpv_get_property/dwidth) {}", mpv_error_string(err));
    }

    if (auto err = mpv_get_property(mpvHandle, "dheight", MPV_FORMAT_INT64, &height); err < MPV_ERROR_SUCCESS)
    {
        logger::warning("(mpv_get_property/dheight) {}", mpv_error_string(err));
    }

    if (width > 0 && height > 0)
    {
        UnloadRenderTexture(targetTexture);
        targetTexture = LoadRenderTexture(width, height);
        SetTextureFilter(targetTexture.texture, TEXTURE_FILTER_BILINEAR);
    }
    else
    {
        logger::warning("(mpv_get_property/dwidth&dheight) {}", "Video dimensions still unavailable");
    }
    return true;
}

bool handleEventPropertyChange(mpv_event *event)
{
    if (context::shouldExit()) { return false; }
    auto prop = static_cast<mpv_event_property *>(event->data);
    if (!prop) { return false; }

    Properties::set(event->reply_userdata, *prop);
    return true;
}
}
}

// ---------- MEDIA PLAYER ----------

namespace MediaPlayer
{
void init()
{
    if (context::shouldExit()) { return; }

    GLFWwindow *mainWindow = glfwGetCurrentContext();
    if (!mainWindow) { return context::requestExit("(MediaPlayer::init) Failed to get current window context"); }

    MediaPlayerState::sharedGLContext = glfwCreateWindow(1, 1, "", nullptr, mainWindow);
    if (!MediaPlayerState::sharedGLContext)
    {
        return context::requestExit("(MediaPlayer::init) Failed to create shared GL context for background init");
    }

    MediaPlayerState::initThread = std::thread(&MediaPlayerState::initWorker);
}

void update()
{
    if (context::shouldExit()) { return; }

    if (MediaPlayerState::initThread.joinable() && MediaPlayerState::isReady.load(std::memory_order_acquire))
    {
        MediaPlayerState::initThread.join();
        glfwDestroyWindow(MediaPlayerState::sharedGLContext);
        MediaPlayerState::sharedGLContext = nullptr;
    }

    if (!isReady()) { return; }

    if (MediaPlayerState::mpvEvents.exchange(false))
    {
        mpv_event *event = mpv_wait_event(MediaPlayerState::mpvHandle, 0);
        while (event->event_id != MPV_EVENT_NONE)
        {
            switch (event->event_id)
            {
            case MPV_EVENT_LOG_MESSAGE:
                if (!MediaPlayerState::handleEventLogMessage(event)) { return; }
                break;
            case MPV_EVENT_VIDEO_RECONFIG:
                if (!MediaPlayerState::handleEventVideoReconfig(event)) { return; }
                break;
            case MPV_EVENT_PROPERTY_CHANGE:
                if (!MediaPlayerState::handleEventPropertyChange(event)) { return; }
                break;
            default: break;
            }

            event = mpv_wait_event(MediaPlayerState::mpvHandle, 0);
        }
    }

    if (MediaPlayerState::mpvRender.exchange(false))
    {
        if (mpv_render_context_update(MediaPlayerState::mpvRenderCtx) & MPV_RENDER_UPDATE_FRAME)
        {
            if (context::shouldExit()) { return; }
            if (MediaPlayerState::targetTexture.id == 0 || MediaPlayerState::targetTexture.texture.width <= 0 ||
                MediaPlayerState::targetTexture.texture.height <= 0)
            {
                return;
            }

            rlDisableBackfaceCulling();
            rlViewport(0, 0, MediaPlayerState::targetTexture.texture.width, MediaPlayerState::targetTexture.texture.height);

            mpv_opengl_fbo fbo{
                .fbo             = static_cast<int>(MediaPlayerState::targetTexture.id),
                .w               = MediaPlayerState::targetTexture.texture.width,
                .h               = MediaPlayerState::targetTexture.texture.height,
                .internal_format = 0,
            };

            int flipY                       = 1;
            mpv_render_param renderParams[] = {
                {MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
                {MPV_RENDER_PARAM_FLIP_Y, &flipY},
                {MPV_RENDER_PARAM_INVALID, nullptr},
            };

            if (auto err = mpv_render_context_render(MediaPlayerState::mpvRenderCtx, renderParams); err < MPV_ERROR_SUCCESS)
            {
                context::requestExit(std::format("(mpv_render_context_render) {}", mpv_error_string(err)).c_str());
            }
            rlViewport(0, 0, GetScreenWidth(), GetScreenHeight());
            rlEnableBackfaceCulling();
        }
    }
}

void shutdown()
{
    if (MediaPlayerState::initThread.joinable()) { MediaPlayerState::initThread.join(); }

    if (MediaPlayerState::sharedGLContext)
    {
        glfwDestroyWindow(MediaPlayerState::sharedGLContext);
        MediaPlayerState::sharedGLContext = nullptr;
    }

    mpv_render_context_free(MediaPlayerState::mpvRenderCtx);
    mpv_terminate_destroy(MediaPlayerState::mpvHandle);
    UnloadRenderTexture(MediaPlayerState::targetTexture);
}

bool isReady() { return MediaPlayerState::isReady.load(std::memory_order_acquire); }
Texture2D texture() { return MediaPlayerState::targetTexture.texture; }

void loadMedia(const char *file)
{
    if (context::shouldExit() || !isReady()) { return; }
    const char *cmd[] = {"loadfile", file, nullptr};
    if (auto err = mpv_command_async(MediaPlayerState::mpvHandle, 0, cmd); err < MPV_ERROR_SUCCESS)
    {
        return context::requestExit(std::format("(mpv_command_async/loadfile) {}", mpv_error_string(err)).c_str());
    }
}

void play()
{
    if (context::shouldExit() || !isReady()) { return; }
    int flag = 0;
    if (auto err = mpv_set_property(MediaPlayerState::mpvHandle, "pause", MPV_FORMAT_FLAG, &flag); err < MPV_ERROR_SUCCESS)
    {
        return context::requestExit(std::format("(mpv_set_property/pause) {}", mpv_error_string(err)).c_str());
    }
}

void pause()
{
    if (context::shouldExit() || !isReady()) { return; }
    int flag = 1;
    if (auto err = mpv_set_property(MediaPlayerState::mpvHandle, "pause", MPV_FORMAT_FLAG, &flag); err < MPV_ERROR_SUCCESS)
    {
        return context::requestExit(std::format("(mpv_set_property/pause) {}", mpv_error_string(err)).c_str());
    }
}

void seek(double seconds, bool isAbsolute)
{
    if (context::shouldExit() || !isReady()) { return; }
    std::string time  = std::format("{}", seconds);
    const char *cmd[] = {"seek", time.c_str(), isAbsolute ? "absolute" : "relative", nullptr};
    if (auto err = mpv_command_async(MediaPlayerState::mpvHandle, 0, cmd); err < MPV_ERROR_SUCCESS)
    {
        return context::requestExit(std::format("(mpv_command_async/seek) {}", mpv_error_string(err)).c_str());
    }
}

void volume(double value, bool isAbsolute)
{
    if (context::shouldExit() || !isReady()) { return; }
    double volValue = Properties::get(Properties::details::PropDoubleId::Volume);
    volValue        = std::clamp(isAbsolute ? value : volValue + value, 0.0, 100.0);
    if (auto err = mpv_set_property(MediaPlayerState::mpvHandle, "volume", MPV_FORMAT_DOUBLE, &volValue); err < MPV_ERROR_SUCCESS)
    {
        return context::requestExit(std::format("(mpv_set_property/volume) {}", mpv_error_string(err)).c_str());
    }
}

void mute()
{
    if (context::shouldExit() || !isReady()) { return; }
    if (auto err = mpv_set_property_string(MediaPlayerState::mpvHandle, "mute", "yes"); err < MPV_ERROR_SUCCESS)
    {
        return context::requestExit(std::format("(mpv_set_property_string/mute) {}", mpv_error_string(err)).c_str());
    }
}

void unmute()
{
    if (context::shouldExit() || !isReady()) { return; }
    if (auto err = mpv_set_property_string(MediaPlayerState::mpvHandle, "mute", "no"); err < MPV_ERROR_SUCCESS)
    {
        return context::requestExit(std::format("(mpv_set_property_string/mute) {}", mpv_error_string(err)).c_str());
    }
}

// ---------- PROPERTIES ----------

double duration() { return Properties::get(Properties::details::PropDoubleId::Duration); }
double currentTime() { return Properties::get(Properties::details::PropDoubleId::CurrentTime); }
double cacheTime() { return Properties::get(Properties::details::PropDoubleId::CacheTime); }
double volume() { return Properties::get(Properties::details::PropDoubleId::Volume); }

int64_t videoWidth() { return Properties::get(Properties::details::PropInt64Id::VideoWidth); }
int64_t videoHeight() { return Properties::get(Properties::details::PropInt64Id::VideoHeight); }
int64_t frameDropCount() { return Properties::get(Properties::details::PropInt64Id::FrameDropCount); }

const std::string &title() { return Properties::get(Properties::details::PropStringId::Title); }
const std::string &filename() { return Properties::get(Properties::details::PropStringId::Filename); }
const std::string &videoCodec() { return Properties::get(Properties::details::PropStringId::VideoCodec); }
const std::string &hwdec() { return Properties::get(Properties::details::PropStringId::Hwdec); }
const std::string &vo() { return Properties::get(Properties::details::PropStringId::VO); }
const std::string &ao() { return Properties::get(Properties::details::PropStringId::AO); }

bool isMuted() { return Properties::get(Properties::details::PropBoolId::IsMuted); }
bool isPaused() { return Properties::get(Properties::details::PropBoolId::IsPaused); }
bool isPausedForCache() { return Properties::get(Properties::details::PropBoolId::IsPausedForCache); }
bool hasReachedEnd() { return Properties::get(Properties::details::PropBoolId::HasReachedEnd); }
bool hasMedia() { return Properties::get(Properties::details::PropDoubleId::Duration) > 0.0; }
}
}