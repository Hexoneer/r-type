/*
** R-Type
** File description:
** AudioSystem
*/

#pragma once

#include <string>
#include <unordered_map>
#include <vector>
#include "ressource/RessourceManager.hpp"
#include "system/ISystem.hpp"
#include "IAudio.hpp"

/**
 * @brief ECS system that plays sounds and music (client only).
 *
 * Game code names its sounds once with registerSound() / registerMusic(),
 * then asks for them by name with play() / playMusic() (on a shot, an
 * explosion...). Requests are queued and played by update(), which also
 * feeds the music stream, so they all happen at a fixed point of the tick.
 */
class AudioSystem : public ISystem {
public:
    /**
     * @brief Builds the system.
     *
     * @param audio Device to play on; must outlive the system.
     * @param assets Optional cache: play() / playMusic() also accept the names of its Sound / Music
     *               assets (loaded on first use); must outlive the system.
     */
    explicit AudioSystem(IAudio& audio, RessourceManager* assets = nullptr);
    ~AudioSystem() override = default;

    /**
     * @brief Loads a sound effect and gives it a name.
     *
     * @param name Name used by play().
     * @param path File to load.
     * @return true if the file was loaded (re-registering a name replaces it).
     */
    bool registerSound(const std::string& name, const std::string& path);

    /**
     * @brief Loads a music and gives it a name.
     *
     * @param name Name used by playMusic().
     * @param path File to load.
     * @return true if the file was loaded (re-registering a name replaces it).
     */
    bool registerMusic(const std::string& name, const std::string& path);

    /**
     * @brief Queues a sound effect, played on the next update().
     *
     * @param name Name given to registerSound(); unknown names are ignored.
     * @param volume Volume in [0, 1].
     */
    void play(const std::string& name, float volume = 1.0f);

    /**
     * @brief Queues the stop of a sound effect, done on the next update() in order with the plays.
     *
     * @param name Name used by play(); unknown names are ignored.
     */
    void stop(const std::string& name);

    /**
     * @brief Queues a music (replacing the current one) for the next update().
     *
     * @param name Name given to registerMusic(); unknown names are ignored.
     * @param loop Restart the music when it ends.
     */
    void playMusic(const std::string& name, bool loop = true);

    /**
     * @brief Stops the current music immediately and cancels queued musics.
     */
    void stopMusic();

    /**
     * @brief Sets the music volume.
     *
     * @param volume Volume in [0, 1].
     */
    void setMusicVolume(float volume);

    /**
     * @brief Sets the global volume.
     *
     * @param volume Volume in [0, 1].
     */
    void setMasterVolume(float volume);

    /**
     * @brief Volume of every sound effect, multiplied with the one given to play().
     *
     * @param volume 0 (silent) to 1 (default); the music has its own, setMusicVolume().
     */
    void setSoundVolume(float volume);

    /**
     * @brief Plays the queued requests, then feeds the music stream.
     *
     * @param registry Unused.
     * @param dt Unused.
     */
    void update(Registry& registry, Clock::Duration dt) override;

private:
    class Request {
    public:
        uint32_t handle;
        float volume;
        bool music;
        bool loop;
        bool stop = false;   ///< Stops the sound instead of playing it.
    };

    uint32_t resolve(AssetType type, const std::unordered_map<std::string, uint32_t>& registered,
                     const std::string& name);

    IAudio& _audio;
    RessourceManager* _assets;
    std::unordered_map<std::string, uint32_t> _sounds;
    std::unordered_map<std::string, uint32_t> _musics;
    std::vector<Request> _queue;
    float _soundVolume = 1.0f;
};
