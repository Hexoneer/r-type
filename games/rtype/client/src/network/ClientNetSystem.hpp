/*
** R-Type
** File description:
** ClientNetSystem
*/

#pragma once

#include <vector>
#include "system/ISystem.hpp"
#include "InputSystem.hpp"
#include "AudioSystem.hpp"
#include "ChatLog.hpp"
#include "EntityLooks.hpp"
#include "../Visuals/Visuals.hpp"
#include "../Chat/Chat.hpp"
#include "InterpolationClock.hpp"
#include "NetClient.hpp"
#include "WorldSyncTracker.hpp"
#include "../Hud/Hud.hpp"
#include "../Menu/Menu.hpp"
#include "../Scene/Scenes.hpp"
#include "../Voice/VoiceChat.hpp"
#include <array>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

namespace rtype::client {

    /**
     * @brief Connects the client to the server and mirrors the server world
     * in the local Registry (Phase::Net).
     *
     * On the room screen of the menu it asks the server for its rooms and
     * shows them. Each tick it starts the connection when a room is picked, applies the
     * messages received (spawn, positions, destruction) to entities made of a
     * Sprite, a Transform2D that the RenderSystem draws and the NetSnapshots
     * that the InterpolationSystem reads, and sends the
     * player's keys. When the server is lost, it clears the world and shows the
     * menu again.
     */
    class ClientNetSystem : public ISystem {
        public:
            /**
             * @param net Connection to the server; must outlive the system.
             * @param clock Interpolation clock fed with the server ticks; must outlive the system.
             * @param chat Chat lines received from the server, for the chat display; must outlive the system.
             * @param menu Menu that requests the connection.
             * @param chatBox Chat box: no keys sent while a line is typed.
             * @param hud In-game bar fed with the GameStatus messages.
             * @param audio Plays the shots and the explosions.
             * @param input Source of the player's actions.
             * @param scenes Level scene while in a game, menu scene otherwise.
             * @param looks How each entity kind is shown (entities.json); must outlive the system.
             * @param visuals Explosions, shot volumes and name tags (visuals.json); must outlive the system.
             * @param host Server address.
             * @param port Server port.
             */
            ClientNetSystem(NetClient &net, InterpolationClock &clock, ChatLog &chat, Menu &menu, const Chat &chatBox, Hud &hud, AudioSystem &audio,
                            const InputSystem &input, GameScenes &scenes, const EntityLooks &looks, const Visuals &visuals,
                            std::string host, uint16_t port);
            ~ClientNetSystem() override = default;

            /// @brief Sends and receives the packets of the tick and applies them to the client.
            /// @param registry ECS world of the client.
            /// @param dt Duration of the tick.
            void update(Registry &registry, Clock::Duration dt) override;

            /// @brief Tells whether a login succeeded (NetClient::getUsername() is the account), until the next one starts.
            /// @return true while logged in.
            bool loggedIn() const { return _loggedIn; }

            /// @brief Tells whether the game is stopped by a pause: ours (right away) or another player's (told by the GameStatus).
            /// @return true while paused.
            bool paused() const;

        private:
            void browseRooms(Registry &registry, Clock::Duration dt);
            void stopBrowsing();
            void updateScoreboard(Registry &registry, Clock::Duration dt);
            void startLogin(const Menu::Credentials &credentials);
            void checkLogin(Registry &registry);
            void syncSettings(Registry &registry);
            void startGame(Registry &registry, const Menu::JoinRequest &request);
            void leaveGame(Registry &registry);
            void handleMessage(Registry &registry, const ServerMessage &msg);
            void spawnEntity(Registry &registry, const protocol::EntitySpawnMsg &spawn);
            void destroyEntity(Registry &registry, uint32_t id);
            /// @brief Applies a complete WorldSync: adds what the client missed, removes what is gone (silently).
            /// @param registry ECS world of the client.
            /// @param world Every entity of the server at the tick of the sync.
            void applyWorldSync(Registry &registry, const std::vector<protocol::EntitySpawnMsg> &world);
            void explode(Registry &registry, EntityHandle entity, protocol::EntityKind kind);
            void updateDying(Registry &registry, Clock::Duration dt);
            void playShot(Registry &registry, const protocol::EntitySpawnMsg &missile, const std::string &sound);
            void clearWorld(Registry &registry);
            void syncNameTags(Registry &registry);
            EntityHandle spawnNameTag(Registry &registry, EntityHandle ship, const std::string &name, bool self);
            void sendInput();
            void sendVoice();

            NetClient &_net;
            InterpolationClock &_clock;
            ChatLog &_chat;
            Menu &_menu;
            const Chat &_chatBox;
            Hud &_hud;
            AudioSystem &_audio;
            const InputSystem &_input;
            GameScenes &_scenes;
            const EntityLooks &_looks;
            const Visuals &_visuals;   // explosions, shot volumes, name tags (visuals.json)
            std::string _host;
            uint16_t _port;
            // Room list asked to the server while the room screen is shown.
            bool _browsing = false;
            bool _serverLost = false;
            float _sinceRoomList = 0.f;
            float _sinceScoreboard = 0.f;
            bool _scoreboardDue = false;   // a request to send as soon as the network thread runs
            // Le menu a lancé la connexion : on ne la relance pas à chaque tick.
            bool _connecting = false;
            bool _inLevel = false;   // the scene of the level of the room is entered
            std::optional<uint8_t> _level;   // played now: the one of the ConnectAck, then of each LevelChange
            // Login screen: credentials sent, waiting for the answer of the server.
            bool _loggingIn = false;
            bool _registering = false;
            bool _loggedIn = false;
            bool _settingsRequested = false;   // waiting for the settings stored in the account
            std::optional<protocol::Settings> _accountSettings;   // last ones stored, keeps the master volume
            uint32_t _inputTick = 0;
            // Entité du serveur : (entité locale, son type).
            using NetEntity = std::pair<EntityHandle, protocol::EntityKind>;
            // Entités du serveur (id réseau -> entité locale et son type).
            std::unordered_map<uint32_t, NetEntity> _world;
            // Destroyed by the server but still shown: the display is DELAY_TICKS behind the server, so a shot
            // removed on impact would vanish that far (about 80 px at 1200 px/s) before reaching its target.
            class Dying {
                public:
                    NetEntity entity;
                    float left;   // seconds before the entity (and its explosion) goes
            };
            std::vector<Dying> _dying;
            // Chunks of the WorldSync messages and the differences they found (5-second safety net).
            WorldSyncTracker _worldSync;
            // Usernames by seat (from GameStatus) and the tag above each ship.
            std::array<std::string, protocol::MAX_PLAYERS> _names{};
            std::unordered_map<uint8_t, EntityHandle> _tags;
            bool _roomPaused = false;   // a player of the room has the pause screen open (GameStatus)
            bool _gameOver = false;     // of the last GameStatus: its end is a new game
            // Push-to-talk (V) with the other players of the room, opened once in a room, closed when leaving it.
            VoiceChat _voice;
    };
}
