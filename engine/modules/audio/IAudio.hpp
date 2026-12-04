/*
** R-Type
** File description:
** IAudio
*/

#pragma once

#include <cstdint>
#include <string>

/**
 * @brief Abstract audio device (sound effects and one background music).
 *
 * The engine only knows this interface; a backend (e.g. RaylibAudio) wraps
 * the actual audio library. Sounds and music are loaded once and then
 * referred to by an opaque handle; 0 means "invalid / failed to load".
 */
class IAudio {
public:
    virtual ~IAudio() = default;

    /**
     * @brief Tells whether the audio device could be opened.
     *
     * @return true if sounds can be played.
     */
    virtual bool isReady() const = 0;

    /**
     * @brief Loads a short sound effect, once per path.
     *
     * @param path File to load.
     * @return Sound handle, or 0 if the file could not be loaded.
     */
    virtual uint32_t loadSound(const std::string& path) = 0;

    /**
     * @brief Loads a music stream, once per path.
     *
     * @param path File to load.
     * @return Music handle, or 0 if the file could not be loaded.
     */
    virtual uint32_t loadMusic(const std::string& path) = 0;

    /**
     * @brief Plays a sound effect from its start (overlapping allowed).
     *
     * @param sound Handle returned by loadSound(); unknown handles are ignored.
     * @param volume Volume in [0, 1].
     */
    virtual void playSound(uint32_t sound, float volume) = 0;

    /**
     * @brief Stops a sound effect that is playing (a long one, played again as long as it is needed).
     *
     * @param sound Handle returned by loadSound(); unknown handles are ignored. Does nothing by default.
     */
    virtual void stopSound(uint32_t sound) { (void)sound; }

    /**
     * @brief Starts a music, stopping the one currently playing.
     *
     * @param music Handle returned by loadMusic(); unknown handles are ignored.
     * @param loop Restart the music when it ends.
     */
    virtual void playMusic(uint32_t music, bool loop) = 0;

    /**
     * @brief Stops the current music, if any.
     */
    virtual void stopMusic() = 0;

    /**
     * @brief Sets the volume of the current and future musics.
     *
     * @param volume Volume in [0, 1].
     */
    virtual void setMusicVolume(float volume) = 0;

    /**
     * @brief Sets the global volume applied to everything.
     *
     * @param volume Volume in [0, 1].
     */
    virtual void setMasterVolume(float volume) = 0;

    /**
     * @brief Feeds the music stream; called once per tick.
     */
    virtual void update() = 0;
};
