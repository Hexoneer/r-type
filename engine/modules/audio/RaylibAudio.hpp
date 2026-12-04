/*
** R-Type
** File description:
** RaylibAudio
*/

#pragma once

#include <memory>
#include "IAudio.hpp"

/**
 * @brief Raylib implementation of IAudio.
 *
 * Opens the audio device on construction. Without a sound card the object is
 * still valid: isReady() is false and every call is a no-op.
 */
class RaylibAudio : public IAudio {
public:
    RaylibAudio();
    ~RaylibAudio() override;
    RaylibAudio(const RaylibAudio&) = delete;
    RaylibAudio& operator=(const RaylibAudio&) = delete;

    bool isReady() const override;
    uint32_t loadSound(const std::string& path) override;
    uint32_t loadMusic(const std::string& path) override;
    void playSound(uint32_t sound, float volume) override;
    void stopSound(uint32_t sound) override;
    void playMusic(uint32_t music, bool loop) override;
    void stopMusic() override;
    void setMusicVolume(float volume) override;
    void setMasterVolume(float volume) override;
    void update() override;

private:
    class Impl;
    std::unique_ptr<Impl> _impl;
};
