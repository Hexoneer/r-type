/*
** R-Type
** File description:
** RaylibAudio
*/

#include "RaylibAudio.hpp"
#include <algorithm>
#include <unordered_map>
#include <raylib.h>

// Raylib's types (Sound, Music...) stay confined to this file.
class RaylibAudio::Impl {
public:
    std::unordered_map<uint32_t, Sound> sounds;
    std::unordered_map<uint32_t, Music> musics;
    std::unordered_map<std::string, uint32_t> soundsByPath;   // 0 caches a failed load
    std::unordered_map<std::string, uint32_t> musicsByPath;
    uint32_t nextId = 1;
    uint32_t current = 0;   // music being played, 0 if none
    float musicVolume = 1.0f;
    bool ready = false;
};

static float clamp01(float v)
{
    return std::clamp(v, 0.0f, 1.0f);
}

RaylibAudio::RaylibAudio()
    : _impl(std::make_unique<Impl>())
{
    InitAudioDevice();
    _impl->ready = IsAudioDeviceReady();
}

RaylibAudio::~RaylibAudio()
{
    if (!_impl->ready)
        return;
    stopMusic();
    for (auto& [id, sound] : _impl->sounds)
        UnloadSound(sound);
    for (auto& [id, music] : _impl->musics)
        UnloadMusicStream(music);
    CloseAudioDevice();
}

bool RaylibAudio::isReady() const
{
    return _impl->ready;
}

uint32_t RaylibAudio::loadSound(const std::string& path)
{
    if (!_impl->ready)
        return 0;
    auto cached = _impl->soundsByPath.find(path);
    if (cached != _impl->soundsByPath.end())
        return cached->second;
    Sound sound = LoadSound(path.c_str());
    uint32_t id = 0;
    if (IsSoundValid(sound)) {
        id = _impl->nextId++;
        _impl->sounds[id] = sound;
    }
    _impl->soundsByPath[path] = id;
    return id;
}

uint32_t RaylibAudio::loadMusic(const std::string& path)
{
    if (!_impl->ready)
        return 0;
    auto cached = _impl->musicsByPath.find(path);
    if (cached != _impl->musicsByPath.end())
        return cached->second;
    Music music = LoadMusicStream(path.c_str());
    uint32_t id = 0;
    if (IsMusicValid(music)) {
        id = _impl->nextId++;
        _impl->musics[id] = music;
    }
    _impl->musicsByPath[path] = id;
    return id;
}

void RaylibAudio::playSound(uint32_t sound, float volume)
{
    auto it = _impl->sounds.find(sound);

    if (it == _impl->sounds.end())
        return;
    SetSoundVolume(it->second, clamp01(volume));
    PlaySound(it->second);
}

void RaylibAudio::stopSound(uint32_t sound)
{
    auto it = _impl->sounds.find(sound);

    if (it != _impl->sounds.end())
        StopSound(it->second);
}

void RaylibAudio::playMusic(uint32_t music, bool loop)
{
    auto it = _impl->musics.find(music);

    if (it == _impl->musics.end())
        return;
    stopMusic();
    it->second.looping = loop;
    SetMusicVolume(it->second, _impl->musicVolume);
    PlayMusicStream(it->second);
    _impl->current = music;
}

void RaylibAudio::stopMusic()
{
    auto it = _impl->musics.find(_impl->current);

    if (it != _impl->musics.end())
        StopMusicStream(it->second);
    _impl->current = 0;
}

void RaylibAudio::setMusicVolume(float volume)
{
    auto it = _impl->musics.find(_impl->current);

    _impl->musicVolume = clamp01(volume);
    if (it != _impl->musics.end())
        SetMusicVolume(it->second, _impl->musicVolume);
}

void RaylibAudio::setMasterVolume(float volume)
{
    if (_impl->ready)
        SetMasterVolume(clamp01(volume));
}

void RaylibAudio::update()
{
    auto it = _impl->musics.find(_impl->current);

    if (it == _impl->musics.end())
        return;
    UpdateMusicStream(it->second);
    if (!it->second.looping && !IsMusicStreamPlaying(it->second))
        _impl->current = 0;   // finished
}
