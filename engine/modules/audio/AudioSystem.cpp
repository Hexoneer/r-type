/*
** R-Type
** File description:
** AudioSystem
*/

#include "AudioSystem.hpp"
#include <algorithm>

AudioSystem::AudioSystem(IAudio& audio, RessourceManager* assets)
    : _audio(audio), _assets(assets)
{
    if (_assets) {
        _assets->setLoader(AssetType::Sound, [this](const std::string& path) { return _audio.loadSound(path); });
        _assets->setLoader(AssetType::Music, [this](const std::string& path) { return _audio.loadMusic(path); });
    }
}

// Handle of a name given to registerSound() / registerMusic(), else of the matching asset; 0 if unknown.
uint32_t AudioSystem::resolve(AssetType type, const std::unordered_map<std::string, uint32_t>& registered,
                              const std::string& name)
{
    auto it = registered.find(name);

    if (it != registered.end())
        return it->second;
    return _assets ? _assets->get(type, name) : 0;
}

bool AudioSystem::registerSound(const std::string& name, const std::string& path)
{
    uint32_t handle = _audio.loadSound(path);

    if (handle == 0)
        return false;
    _sounds[name] = handle;
    return true;
}

bool AudioSystem::registerMusic(const std::string& name, const std::string& path)
{
    uint32_t handle = _audio.loadMusic(path);

    if (handle == 0)
        return false;
    _musics[name] = handle;
    return true;
}

void AudioSystem::play(const std::string& name, float volume)
{
    uint32_t handle = resolve(AssetType::Sound, _sounds, name);

    if (handle != 0)
        _queue.push_back({handle, volume * _soundVolume, false, false});
}

void AudioSystem::stop(const std::string& name)
{
    uint32_t handle = resolve(AssetType::Sound, _sounds, name);

    if (handle != 0)
        _queue.push_back({handle, 0.0f, false, false, true});
}

void AudioSystem::playMusic(const std::string& name, bool loop)
{
    uint32_t handle = resolve(AssetType::Music, _musics, name);

    if (handle != 0)
        _queue.push_back({handle, 1.0f, true, loop});
}

void AudioSystem::stopMusic()
{
    std::erase_if(_queue, [](const Request& r) { return r.music; });
    _audio.stopMusic();
}

void AudioSystem::setMusicVolume(float volume)
{
    _audio.setMusicVolume(volume);
}

void AudioSystem::setSoundVolume(float volume)
{
    _soundVolume = std::clamp(volume, 0.0f, 1.0f);
}

void AudioSystem::setMasterVolume(float volume)
{
    _audio.setMasterVolume(volume);
}

void AudioSystem::update(Registry&, Clock::Duration)
{
    for (const Request& r : _queue) {
        if (r.stop)
            _audio.stopSound(r.handle);
        else if (r.music)
            _audio.playMusic(r.handle, r.loop);
        else
            _audio.playSound(r.handle, r.volume);
    }
    _queue.clear();
    _audio.update();
}
