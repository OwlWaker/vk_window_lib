#include <cmath>
#include <filesystem>
#include <string>
#include <utility>

#include <miniaudio.h>

#include <vk_window_lib/audio.hpp>
#include <vk_window_lib/errors.hpp>

namespace vk_window_lib
{
static void CheckAudio(ma_result result, const char* operation)
{
    if (result != MA_SUCCESS) throw Error(std::string(operation) + ": " + ma_result_description(result));
}

static void RequireVolume(float volume)
{
    if (!std::isfinite(volume) || volume < 0) throw ArgumentError("Audio volume must be finite and nonnegative");
}

struct AudioDevice::Impl
{
    ma_engine engine{};

    Impl()
    {
        CheckAudio(ma_engine_init(nullptr, &engine), "Cannot open the default audio device");
    }

    ~Impl()
    {
        ma_engine_uninit(&engine);
    }
};

struct Sound::Impl
{
    std::shared_ptr<AudioDevice::Impl> device;
    ma_sound voice{};

    Impl(std::shared_ptr<AudioDevice::Impl> owner, std::string_view path, bool stream) : device(std::move(owner))
    {
        if (path.empty() || path.find('\0') != path.npos) throw ArgumentError("Invalid audio file path");

        ma_uint32 flags = MA_SOUND_FLAG_NO_SPATIALIZATION;

        if (stream) flags |= MA_SOUND_FLAG_STREAM;

        else flags |= MA_SOUND_FLAG_DECODE;

        std::filesystem::path filename;
        try
        {
            filename = std::filesystem::path(std::u8string(path.begin(), path.end()));
        }
        catch (const std::filesystem::filesystem_error&)
        {
            throw ArgumentError("Invalid audio file path");
        }
#ifdef _WIN32
        CheckAudio(ma_sound_init_from_file_w(&device->engine, filename.c_str(), flags, nullptr, nullptr, &voice), "Cannot load audio");
#else
        CheckAudio(ma_sound_init_from_file(&device->engine, filename.c_str(), flags, nullptr, nullptr, &voice), "Cannot load audio");
#endif
    }

    ~Impl()
    {
        ma_sound_uninit(&voice);
    }
};

AudioDevice::AudioDevice() : impl_(std::make_shared<Impl>()) {}
AudioDevice AudioDevice::OpenDefault()
{
    return AudioDevice();
}

Sound::Sound(const AudioDevice& device, std::string_view path, bool stream) : impl_(std::make_shared<Impl>(device.impl_, path, stream)) {}

Sound AudioDevice::LoadSound(std::string_view path) const
{
    return Sound(*this, path, false);
}

Sound AudioDevice::OpenMusic(std::string_view path) const
{
    return Sound(*this, path, true);
}

void AudioDevice::SetVolume(float volume)
{
    RequireVolume(volume);
    CheckAudio(ma_engine_set_volume(&impl_->engine, volume), "Cannot set master volume");
}

void Sound::Play()
{
    if (ma_sound_at_end(&impl_->voice)) Seek(0);

    CheckAudio(ma_sound_start(&impl_->voice), "Cannot start playback");
}

void Sound::Pause()
{
    CheckAudio(ma_sound_stop(&impl_->voice), "Cannot pause playback");
}

void Sound::Stop()
{
    Pause();
    Seek(0);
}

void Sound::Seek(float seconds)
{
    if (!std::isfinite(seconds) || seconds < 0 || seconds > GetDuration()) throw ArgumentError("Audio seek position is outside the track");

    CheckAudio(ma_sound_seek_to_second(&impl_->voice, seconds), "Cannot seek audio");
}

void Sound::SetLooping(bool looping)
{
    ma_sound_set_looping(&impl_->voice, looping);
}

void Sound::SetVolume(float volume)
{
    RequireVolume(volume);
    ma_sound_set_volume(&impl_->voice, volume);
}

bool Sound::IsPlaying() const
{
    return ma_sound_is_playing(&impl_->voice) != 0;
}

float Sound::GetDuration() const
{
    float seconds{};
    CheckAudio(ma_sound_get_length_in_seconds(&impl_->voice, &seconds), "Cannot read audio duration");
    return seconds;
}

float Sound::GetPosition() const
{
    float seconds{};
    CheckAudio(ma_sound_get_cursor_in_seconds(&impl_->voice, &seconds), "Cannot read audio position");
    return seconds;
}
}
