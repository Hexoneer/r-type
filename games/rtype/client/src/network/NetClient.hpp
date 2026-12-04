/*
** NetClient
** File description:
** NetClient
*/

#pragma once

#include "ThreadSafeQueue.hpp"
#include "UdpSocket.hpp"
#include "Reliability.hpp"
#include "../../../shared/protocol/Messages.hpp"
#include "../../../shared/protocol/Packet.hpp"
#include "../../../shared/protocol/ProtocolError.hpp"

#include <iostream>
#include <atomic>
#include <chrono>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <unordered_set>

namespace rtype::client {

    /// A message of the server: (opcode, raw payload), decoded with protocol::decode().
    using ServerMessage = std::pair<protocol::OpCode, std::vector<uint8_t>>;

    /**
     * @brief Client side of the protocol: login, seat in a room, reliable messages, heartbeats.
     *
     * The packets are sent and received by a network thread; the game reads what came with
     * poll() and the other poll functions, and sends with send() and the send functions.
     */
    class NetClient {
        public:
            /// @brief Where the client is in the protocol.
            enum class State {
                Disconnected,   ///< Not started, failed or left.
                Authenticating, ///< Login or Register sent, waiting for the AuthResult.
                LoggedIn,       ///< login() succeeded, the client is not in a room.
                Connecting,     ///< Connect sent, waiting for the ConnectAck.
                Connected       ///< Seated in a room.
            };

            static constexpr std::chrono::milliseconds CONNECT_RETRY_INTERVAL{500};   ///< Delay before a Login or Connect is sent again.
            static constexpr int MAX_CONNECT_ATTEMPTS = 10;                           ///< Sends of a Login or Connect before giving up.
            static constexpr std::chrono::milliseconds TICK_INTERVAL{100};            ///< Period of the checks of the network thread.
            static constexpr std::chrono::milliseconds HEARTBEAT_INTERVAL{500};       ///< A Heartbeat is sent when nothing else was for this long.
            static constexpr std::chrono::seconds SERVER_TIMEOUT{3};                  ///< The server is lost when it sent nothing for this long.
            static constexpr std::chrono::seconds ROOM_LIST_INTERVAL{1};              ///< Period of the RoomListRequest while browsing.
            static constexpr std::chrono::milliseconds SETTINGS_RETRY_INTERVAL{500};  ///< Delay before a settings request is sent again.
            static constexpr int MAX_SETTINGS_ATTEMPTS = 5;                           ///< Sends of a settings request before giving up.

            /// @brief Builds a stopped client.
            NetClient();
            /// @brief Stops the network thread.
            ~NetClient();

            NetClient(const NetClient &) = delete;
            NetClient &operator=(const NetClient &) = delete;

            /**
             * @brief Account used by the next connect().
             *
             * @param username Account name.
             * @param password Password.
             * @param registerAccount Creates the account instead of logging in to it.
             */
            void setCredentials(const std::string &username, const std::string &password, bool registerAccount);

            /**
             * @brief Logs in with the credentials, then joins the room with the token received.
             *
             * @param host Address of the server.
             * @param port Port of the server.
             * @param roomId Room to join, or protocol::ANY_ROOM to let the server pick one.
             * @param level Level of the room if this connection opens it (ignored for an open room).
             * @param rules Rules of the room if this connection opens it, one value per rule of rules.json (empty: the
             * defaults; ignored for an open room).
             */
            void connect(const std::string &host, uint16_t port, uint32_t roomId = protocol::ANY_ROOM, uint8_t level = 0,
                         std::vector<uint16_t> rules = {});
            /**
             * @brief Only checks the credentials (or creates the account), without joining a room.
             *
             * Ends in State::LoggedIn, or State::Disconnected with getAuthError(). The next
             * connect() logs in again: the server keeps the same token for the same socket.
             *
             * @param host Address of the server.
             * @param port Port of the server.
             */
            void login(const std::string &host, uint16_t port);
            /// @brief Asks the server for its open rooms every ROOM_LIST_INTERVAL, without
            /// joining one, until disconnect().
            /// @param host Address of the server.
            /// @param port Port of the server.
            /// @return false if the address cannot be resolved.
            bool browse(const std::string &host, uint16_t port);
            /// @brief Leaves the room (Disconnect) and stops the network thread.
            void disconnect();

            /// @brief Where the client is in the protocol.
            /// @return The state.
            State getState() const;
            /// @brief Seat given by the server.
            /// @return The player id, nullopt before the ConnectAck.
            std::optional<uint8_t> getPlayerId() const;
            /// @brief Room the server seated us in (the one picked by a quick join too).
            /// @return The room id, nullopt before.
            std::optional<uint32_t> getRoomId() const;
            /// @brief Level played in that room (from the ConnectAck).
            /// @return The level, nullopt before.
            std::optional<uint8_t> getLevel() const;
            /// @brief Name given to setCredentials(), the one the server shows in the chat once logged in.
            /// @return The account name.
            const std::string &getUsername() const { return _username; }
            /**
             * @brief Why the server refused the last connect().
             *
             * @return The reason, nullopt if it did not.
             */
            std::optional<protocol::RefuseReason> getRefuseReason() const;
            /**
             * @brief Why the last connect() could not log in.
             *
             * @return The result, nullopt if it did not fail there.
             */
            std::optional<protocol::AuthResult> getAuthError() const;
            /**
             * @brief Tells whether the account we are logged in with has the admin flag of the server database.
             *
             * @return true for an admin account.
             */
            bool isAdmin() const { return _admin && _state != State::Disconnected; }
            /**
             * @brief Why the server removed us from the room (kick, ban, game won).
             *
             * @return The reason, nullopt if it did not.
             */
            std::optional<protocol::KickReason> getKickReason() const;

            /// @brief Next message of the server for the game, if any.
            /// @return The message, nullopt when there is none.
            std::optional<ServerMessage> poll();
            /// @brief Next room list received while browsing.
            /// @return The list, nullopt if none.
            std::optional<protocol::RoomListMsg> pollRoomList();
            /**
             * @brief Asks the server for the best scores, answered in pollScoreboard().
             *
             * Not resent if lost: call it again. Works logged in, browsing or in a room.
             *
             * @return false, without sending, if the client is not started (no connect(), login() or browse()).
             */
            bool requestScoreboard();

            /// @brief Answer to requestScoreboard().
            /// @return The scores, nullopt if none came.
            std::optional<protocol::ScoreboardMsg> pollScoreboard();

            /**
             * @brief Asks the server for the settings stored in the account, answered in pollSettings().
             *
             * Uses the token of the last login: call it right after a login() that succeeded.
             * Sent again every SETTINGS_RETRY_INTERVAL until the answer, MAX_SETTINGS_ATTEMPTS
             * times at most. If the network thread is stopped, sent when it starts again (browse()).
             */
            void requestSettings();
            /**
             * @brief Stores the settings in the account, sent again like requestSettings().
             *
             * The server answers with what it stored, in pollSettings(). Replaces an exchange
             * still waiting for its answer.
             *
             * @param settings Settings to store.
             * @return false, without sending, if @p settings are invalid.
             */
            bool saveSettings(const protocol::Settings &settings);
            /// @brief Answer to requestSettings() or saveSettings().
            /// @return The answer, nullopt if none.
            std::optional<protocol::SettingsMsg> pollSettings();

            /// @brief Sends a message to the server; ignored when not seated in a room.
            /// @tparam Msg Message class.
            /// @param msg The message.
            template <typename Msg>
            void send(const Msg &msg)
            {
                if (_state != State::Connected)
                    return;

                protocol::BinaryWriter writer;
                msg.serialize(writer);
                postSend(Msg::opcode, writer.getData());
            }

            /**
             * @brief Sends a chat line to the room; not resent if lost.
             *
             * @param text The line.
             * @return false, without sending, if not in a room or @p text is invalid.
             */
            bool sendChat(const std::string &text);

            /**
             * @brief Asks the server to run a cheat ("<name> [args]"); only done for an admin account.
             *
             * @param text The command.
             * @return false, without sending, if not in a room or @p text is invalid.
             */
            bool sendCheat(const std::string &text);

            /**
             * @brief Sends one Opus frame (20 ms) of the player's voice to the room; not resent if lost.
             *
             * @param data The Opus frame.
             * @return false, without sending, if not in a room or @p data is empty or too large.
             */
            bool sendVoice(const std::vector<uint8_t> &data);

        private:
            bool resolve(const std::string &host, uint16_t port);
            void startThread();
            void sendRoomListRequest();
            void sendAuth();
            void sendConnect();
            void sendSettings();
            void handleAuthResult(const protocol::AuthResultMsg &msg);
            void onReceive(const uint8_t *data, std::size_t size, const net::UdpSocket::Endpoint &from);
            void sendRaw(protocol::OpCode opcode, const std::vector<uint8_t> &payload);
            void postSend(protocol::OpCode opcode, std::vector<uint8_t> payload);
            void scheduleTick();
            void tick();
            bool acceptSequence(uint32_t sequence, protocol::OpCode opcode);
            void sendAck(uint32_t sequence);

            asio::io_context _ctx;
            net::UdpSocket _socket;
            asio::steady_timer _timer;
            std::thread _thread;

            net::UdpSocket::Endpoint _server;
            std::atomic<State> _state{State::Disconnected};
            std::atomic<int> _playerId{-1};
            std::atomic<int64_t> _joinedRoom{-1};
            std::atomic<int> _joinedLevel{-1};
            std::atomic<int> _refuseReason{-1};
            std::atomic<int> _authError{-1};
            std::atomic<bool> _admin{false};
            std::atomic<int> _kickReason{-1};
            std::atomic<bool> _browsing{false};
            std::string _username;
            std::string _password;
            bool _registerAccount = false;
            bool _loginOnly = false;   // login(): stop after the answer to the credentials.
            uint64_t _token = 0;   // The server forgets it when we leave: asked again by each connect().
            uint32_t _roomId = protocol::ANY_ROOM;
            uint8_t _level = 0;
            std::vector<uint16_t> _rules;   // of the room this connection opens
            int _connectAttempts = 0;
            std::chrono::steady_clock::time_point _lastSent;
            std::chrono::steady_clock::time_point _lastReceived;
            uint32_t _sequence = 0;
            net::SequenceFilter _received;            // Duplicates and late states dropped.
            net::ReliableReceiver _handledReliable;   // Reliable messages already handled.
            // Settings exchange waiting for its answer (network thread only): nullopt for a request.
            bool _settingsPending = false;
            std::optional<protocol::Settings> _settingsToSave;
            int _settingsAttempts = 0;
            std::chrono::steady_clock::time_point _settingsLastSent;

            net::ThreadSafeQueue<ServerMessage> _messages;
            net::ThreadSafeQueue<protocol::RoomListMsg> _roomLists;
            net::ThreadSafeQueue<protocol::ScoreboardMsg> _scoreboards;
            net::ThreadSafeQueue<protocol::SettingsMsg> _settings;
    };
}
