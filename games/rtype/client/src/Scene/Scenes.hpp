/*
** R-Type
** File description:
** Scenes
*/

#ifndef SCENES_HPP_
#define SCENES_HPP_

#include <cstdint>
#include <string>
#include <vector>
#include "AudioSystem.hpp"
#include "ressource/RessourceManager.hpp"
#include "system/Scene.hpp"

namespace rtype::client {

    constexpr const char *MENU_SCENE_FILE = "scenes/menu.json";      ///< Scene file of the menus.
    /// Level scenes, in the order of their number: the same list as the server, which runs their waves.
    constexpr const char *LEVEL_LIST_FILE = "scenes/levels.json";

    /**
     * @brief The scenes of the client, read from their scene files (the .json of scenes/, shared with the server for
     * the levels). The engine runs the "systems" of the current scene; the client plays its "music".
     *
     * A level may also name a "boss_music": played in a loop from the moment its boss shows up (its life in the
     * GameStatus) until it is gone. Beaten, it leaves the silence until the next level starts with its own music;
     * after a game over, the level music starts again with the new game. Only the changes play a music: the
     * GameStatus sent again and again never restarts it.
     *
     * The menu scene outside of a game, the scene of the level of the room from the moment it is joined
     * until the game is left (the pause included). Changed by the ClientNetSystem, which starts and ends the games.
     */
    class GameScenes {
        public:
            /// @brief Builds the scenes.
            /// @param scheduler Runs the systems of the current scene.
            /// @param audio Plays the music of the current scene.
            /// @param assets The musics known (assets/sounds): a scene naming another one gets a warning.
            GameScenes(Scheduler &scheduler, AudioSystem &audio, const RessourceManager &assets);

            /// @brief Reads the scene files: after the scene systems they list are registered.
            /// @throws std::runtime_error If a scene file is invalid.
            void load();

            /// @brief Name shown for each level, in the order of their number: its "title", or its name.
            /// @return The names.
            std::vector<std::string> levelTitles() const;

            /// @brief Enters the menu scene.
            /// @param registry ECS world of the client.
            void enterMenu(Registry &registry);
            /// @brief Enters the scene of a level; a level this client does not know (an older level list) plays the first one.
            /// @param registry ECS world of the client.
            /// @param level Number of the level.
            void enterLevel(Registry &registry, uint8_t level);
            /// @brief The same level starts again (after a game over): its music from the beginning.
            void restartMusic();
            /// @brief Whether the boss of the level is on the screen: its "boss_music" starts when it shows up,
            /// and stops when it is gone. Nothing happens while the answer stays the same.
            /// @param present true while the GameStatus gives a boss life above 0 (and no game over).
            void setBoss(bool present);
            /// @brief Tells whether the boss music is the one playing.
            /// @return true from the boss showing up until it is gone or the scene changes.
            bool bossMusicPlaying() const { return _bossPlaying; }
            /// @brief The name of the scene of the level played.
            /// @return Its name, empty in the menu.
            const std::string &levelScene() const { return _levelScene; }
            /**
             * @brief The data of the scene of the level played (its "stage", its "spawns"...).
             *
             * @return The data, nullptr in the menu.
             */
            const nlohmann::json *levelData() const;

        private:
            std::string musicOf(const Scene &scene, const char *key) const;

            AudioSystem &_audio;
            const RessourceManager &_assets;
            std::string _music;       // of the current scene, empty without one
            std::string _bossMusic;   // "boss_music" of the current scene, empty without one
            bool _boss = false;         // the boss is on the screen
            bool _bossPlaying = false;  // its music replaced the one of the level
            SceneManager _scenes;
            std::string _menuScene;
            std::vector<std::string> _levelScenes;
            std::string _levelScene;
    };
}

#endif /* !SCENES_HPP_ */
