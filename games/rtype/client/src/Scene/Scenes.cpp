/*
** R-Type
** File description:
** Scenes
*/

#include "Scenes.hpp"
#include <iostream>

namespace rtype::client {

    GameScenes::GameScenes(Scheduler &scheduler, AudioSystem &audio, const RessourceManager &assets)
        : _audio(audio), _assets(assets), _scenes(scheduler)
    {
        // "music": optional, the music in progress goes on without it.
        _scenes.onEnter([this](const Scene &scene, Registry &) {
            _boss = false;
            _bossPlaying = false;
            _bossMusic = musicOf(scene, "boss_music");
            if (scene.data.contains("music")) {
                _music = scene.data["music"].get<std::string>();
                _audio.playMusic(_music);
            }
        });
    }

    std::string GameScenes::musicOf(const Scene &scene, const char *key) const
    {
        if (!scene.data.contains(key) || !scene.data[key].is_string())
            return "";
        const std::string name = scene.data[key].get<std::string>();

        // A file missing from assets/sounds: the music of the level goes on.
        return _assets.has(AssetType::Music, name) ? name : "";
    }

    void GameScenes::load()
    {
        _menuScene = _scenes.load(MENU_SCENE_FILE).name;
        for (const std::string &path : Scene::loadList(LEVEL_LIST_FILE)) {
            const Scene &scene = _scenes.load(path);

            _levelScenes.push_back(scene.name);
            for (const char *key : {"music", "boss_music"}) {
                if (scene.data.contains(key) && musicOf(scene, key).empty())
                    std::cerr << "[client] " << path << ": no music " << scene.data[key].dump()
                              << " in assets/sounds" << std::endl;
            }
        }
    }

    std::vector<std::string> GameScenes::levelTitles() const
    {
        std::vector<std::string> titles;

        for (const std::string &name : _levelScenes) {
            const Scene *scene = _scenes.find(name);

            titles.push_back(scene->data.contains("title") ? scene->data["title"].get<std::string>() : name);
        }
        return titles;
    }

    void GameScenes::enterMenu(Registry &registry)
    {
        _levelScene.clear();
        _scenes.change(_menuScene, registry);
    }

    void GameScenes::enterLevel(Registry &registry, uint8_t level)
    {
        if (level >= _levelScenes.size()) {
            std::cerr << "[client] unknown level " << level + 1 << ": " << LEVEL_LIST_FILE << " differs from the server" << std::endl;
            level = 0;
        }
        _levelScene = _levelScenes[level];
        _scenes.change(_levelScenes[level], registry);
    }

    const nlohmann::json *GameScenes::levelData() const
    {
        const Scene *scene = _levelScene.empty() ? nullptr : _scenes.find(_levelScene);

        return scene ? &scene->data : nullptr;
    }

    void GameScenes::restartMusic()
    {
        _boss = false;
        _bossPlaying = false;
        if (!_music.empty())
            _audio.playMusic(_music);
    }

    void GameScenes::setBoss(bool present)
    {
        if (present == _boss)
            return;
        _boss = present;
        if (present && !_bossMusic.empty()) {
            _audio.playMusic(_bossMusic);
            _bossPlaying = true;
        } else if (!present && _bossPlaying) {
            // Beaten (the next level brings its music) or game over (the new game restarts the level music).
            _audio.stopMusic();
            _bossPlaying = false;
        }
    }
}
