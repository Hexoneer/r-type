/*
** R-Type
** File description:
** ConsoleSystem
*/

#pragma once

#include "AudioSystem.hpp"
#include "console/DevConsole.hpp"
#include "ecs/IComponents.hpp"
#include "../network/NetClient.hpp"
#include "ressource/RessourceManager.hpp"
#include <string>

namespace rtype::client {

    /**
     * @brief Seconds left before an entity shown by the console disappears.
     */
    class Lifetime : public IComponents {
        public:
            /// @brief Builds the lifetime.
            /// @param seconds Seconds before the entity disappears.
            explicit Lifetime(float seconds) : seconds(seconds) {}
            ~Lifetime() override = default;

            float seconds;   ///< Seconds left.
    };

    /**
     * @brief Developer terminal of the client: the DevConsole of the engine with the commands of R-Type
     * (Phase::Logic).
     *
     * The lines are typed in the terminal that started the client, or in the chat after a '/'. The
     * commands only act on this client and only use its own files:
     *
     * @verbatim
     *   sound <name>              play assets/sounds/<name> once
     *   sprite <name> [x y]       show assets/sprites/<name> at (x, y) for a few seconds
     *   script <name>             run scripts/client/<name>.py (client built with scripting)
     *   cheat [name] [args]       asks the server to run a cheat of scripts/cheats.py on the game
     *                             (no name: "help"); the server checks the admin flag and answers in the chat
     * @endverbatim
     *
     * The others are refused unless the account the client is logged in with has the
     * admin flag in the database of the server (NetClient::isAdmin()).
     * The same actions are given to the client scripts by the Python module `client`.
     */
    class ConsoleSystem : public DevConsole {
        public:
            static constexpr float SPRITE_DURATION = 4.f;   ///< seconds a sprite stays on screen
            static constexpr float SPRITE_SCALE = 2.f;      ///< same scale as the sprites of the game
            static constexpr int SPRITE_LAYER = 3;          ///< above the entities and the explosions
            static constexpr const char *SCRIPTS_DIR = "scripts/client";   ///< Folder of the client scripts.

            /**
             * @brief Builds the console and registers the commands of R-Type.
             *
             * @param audio Plays the sounds; must outlive the system.
             * @param assets Textures and sounds by name; must outlive the system.
             * @param net Tells whether the account is an admin; must outlive the system.
             */
            ConsoleSystem(AudioSystem &audio, RessourceManager &assets, NetClient &net);
            ~ConsoleSystem() override;

            /// @brief Runs the lines typed since the last tick and removes the expired entities.
            /// @param registry ECS world of the client.
            /// @param dt Duration of the tick.
            void update(Registry &registry, Clock::Duration dt) override;

            /**
             * @brief Plays assets/sounds/&lt;name&gt; once.
             *
             * @param name Name of the sound.
             * @return false if there is no such sound.
             */
            bool playSound(const std::string &name);

            /**
             * @brief Shows assets/sprites/&lt;name&gt; with its top-left corner at (x, y), then removes it.
             *
             * @param registry ECS world of the client.
             * @param name Name of the sprite.
             * @param x Left edge.
             * @param y Top edge.
             * @param seconds Seconds before it is removed.
             * @return false if there is no such sprite.
             */
            bool showSprite(Registry &registry, const std::string &name, float x, float y, float seconds = SPRITE_DURATION);

            /**
             * @brief Starts scripts/client/&lt;name&gt;.py.
             *
             * @param registry ECS world of the client.
             * @param name Name of the script.
             * @return false if there is no such script.
             */
            bool loadScript(Registry &registry, const std::string &name);

            /**
             * @brief The console of this client, for the Python bindings.
             * @return The console.
             * @throws std::runtime_error if there is none.
             */
            static ConsoleSystem &current();

        private:
            // Refuses every command but cheat to an account without the admin flag.
            std::optional<std::string> check(const std::string &command) const;
            void report(const char *what, const std::string &name, const char *why);

            AudioSystem &_audio;
            RessourceManager &_assets;
            NetClient &_net;
    };
}
