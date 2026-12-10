#pragma once

#include <memory>
#include <string_view>

namespace vk_window_lib
{
class Sound;

// Opens the default playback device. Loaded voices retain the device and mixer.
class AudioDevice
{
  public:
    static AudioDevice OpenDefault();
    AudioDevice(const AudioDevice&) noexcept = default;
    AudioDevice& operator=(const AudioDevice&) noexcept = default;
    Sound LoadSound(std::string_view path) const;
    Sound OpenMusic(std::string_view path) const;
    void SetVolume(float volume);

  private:
    friend class Sound;
    AudioDevice();
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

// Copies control the same voice. Load another voice for independent playback.
class Sound
{
  public:
    Sound(const Sound&) noexcept = default;
    Sound& operator=(const Sound&) noexcept = default;
    void Play();
    void Pause();
    void Stop();
    void Seek(float seconds);
    void SetLooping(bool looping);
    void SetVolume(float volume);
    bool IsPlaying() const;
    float GetDuration() const;
    float GetPosition() const;

  private:
    friend class AudioDevice;
    struct Impl;
    explicit Sound(const AudioDevice& device, std::string_view path, bool stream);
    std::shared_ptr<Impl> impl_;
};
}
