/*
** NetServer
** File description:
** NetServer
*/

#pragma once

#include "rules/RuleSet.hpp"
#include "ThreadSafeQueue.hpp"
#include "UdpSocket.hpp"
#include "Reliability.hpp"
#include "../../../shared/protocol/Messages.hpp"
#include "../../../shared/protocol/Packet.hpp"
#include "../../../shared/protocol/ProtocolError.hpp"
#include "../auth/AccountStore.hpp"
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace rtype::server {

    inline const std::string ACCOUNTS_PATH = RTYPE_ACCOUNTS_FILE;   ///< Database of the accounts (set by CMake).
    inline const std::string STATS_PATH = "utils/net_stats.csv";   ///< Traffic samples written every SAMPLE_INTERVAL.

    /// @brief What happened on the network for a room, read by the RoomsSystem with NetServer::poll().
    class NetEvent {
    public:
        /// @brief Kind of event.
        enum class Type {
            Connected,     ///< A player took a seat.
            Disconnected,  ///< A player left (reason).
            Message,       ///< A message of a seated player (opcode, payload).
            RoomClosed     ///< The last player left: the room can be destroyed.
        };

        Type type = Type::Message;  ///< Kind of event.
        uint32_t roomId = 0;        ///< Room the event belongs to.
        uint32_t generation = 0;   ///< Opening of the room the event belongs to (see NetServer).
        uint8_t playerId = 0;   ///< Slot of the player inside its room.
        uint8_t level = 0;      ///< Level played in the room (index in the level list), to open it.
        std::vector<uint16_t> rules;   ///< Rules of the room (one value per rule of rules.json), to open it (Connected).
        std::string username;   ///< Account of the player, for the logs (Connected and Disconnected).

        protocol::LeaveReason reason = protocol::LeaveReason::Quit;   ///< Why the player left (Disconnected).
        protocol::OpCode opcode = protocol::OpCode::Heartbeat;        ///< Opcode of the message (Message).
        std::vector<uint8_t> payload;                                 ///< Payload of the message (Message).

        /// @brief Decodes the message of the event.
        /// @tparam Msg Message class expected.
        /// @return The message, or nullopt if the opcode differs or the payload is malformed.
        template <typename Msg>
        std::optional<Msg> decode() const
        {
            return protocol::decode<Msg>(opcode, payload);
        }
    };

    /**
     * @brief Server networking, shared by every room.
     *
     * Every client talks to the same port. A client may ask for a room id
     * (below MAX_ROOMS) in its Connect: it joins that room if it has a free
     * slot, or opens it if it is not open. Without a room id (ANY_ROOM), it
     * joins the first room that has a free slot (a room holds MAX_PLAYERS
     * players), a new room with the smallest free id is opened when all of
     * them are full. A room opened by a Connect plays the level it asks for
     * (an index below setLevelCount()) with the rules it asks for (made valid by
     * setRules(); a quick join opens it with the defaults); a Connect to an open room
     * joins it whatever its level and rules. A client that cannot be seated gets a ConnectRefused with
     * the reason. A room is closed when its last player leaves, its id can
     * then be opened again. Anyone, seated or not, can ask for the list of the
     * open rooms (RoomListRequest), to pick one from a menu, and for the best
     * scores of the accounts (ScoreboardRequest).
     *
     * Each opening of a room gets a new generation, given in its events. The
     * game of a closed room may still send a few messages before its thread
     * stops: sendTo() and broadcast() take the generation of the sender and
     * drop the message if the room was closed (and maybe opened again) since.
     */
    class NetServer {
        public:
            static constexpr std::size_t MAX_ROOMS = protocol::MAX_ROOMS;              ///< Rooms open at most.
            static constexpr std::chrono::milliseconds RESEND_INTERVAL{100};          ///< Period of the check of the unacknowledged packets.
            static constexpr std::chrono::milliseconds RESEND_DELAY{200};             ///< A reliable packet not acknowledged after this delay is sent again.
            static constexpr int MAX_RETRIES = 10;                                    ///< Sends of a reliable packet before giving up.
            static constexpr std::chrono::seconds TIMEOUT{3};                         ///< A seated client silent for this long is disconnected (Timeout).
            static constexpr std::chrono::milliseconds TIMEOUT_CHECK_INTERVAL{500};   ///< Period of the timeout check.
            static constexpr std::chrono::seconds LOGIN_TIMEOUT{30};                  ///< A token not used to take a seat expires after this delay.
            static constexpr int KICK_NOTICE_COPIES = 3;                              ///< Copies of a Kicked sent (it is not acknowledged).
            static constexpr std::chrono::seconds SAMPLE_INTERVAL{1};                 ///< Period of the traffic samples (STATS_PATH).
            static constexpr uint32_t MAX_PACKETS_PER_SECOND = 215;                   ///< Packets accepted per client and per second; more are dropped.
            static constexpr std::chrono::milliseconds CHAT_COOLDOWN{500};            ///< Shortest delay between two chat lines of a client.

            /// @brief Opens the UDP socket and the account database.
            /// @param port Port to listen on.
            explicit NetServer(uint16_t port);
            /// @brief Stops the network thread.
            ~NetServer();

            NetServer(const NetServer &) = delete;
            NetServer &operator=(const NetServer &) = delete;

            /// @brief Starts the network thread (receive, resend, timeouts); does nothing if already started.
            void start();
            /// @brief Stops the network thread and waits for it; does nothing if not started.
            void stop();

            /// @brief Sets the number of levels a new room can play (the level list of the RoomsSystem). Before start().
            /// @param count Number of levels.
            void setLevelCount(uint8_t count) { _levelCount = count; }
            /// @brief Sets the rules a new room can be opened with (rules.json). Before start().
            /// @param rules The rules.
            void setRules(rules::RuleSet rules) { _ruleSet = std::move(rules); }
            /// @brief The room goes on with another level: the room list shows it, its players get a LevelChange.
            /// Thread-safe (posted to the network thread); ignored if the room was closed since.
            /// @param roomId Id of the room.
            /// @param generation Generation of the room.
            /// @param level Number of the new level.
            void setRoomLevel(uint32_t roomId, uint32_t generation, uint8_t level);
            /// @brief The last level is beaten: every player of the room gets a Kicked (Finished) and leaves it.
            /// Thread-safe; ignored if the room was closed since.
            /// @param roomId Id of the room.
            /// @param generation Generation of the room.
            void finishRoom(uint32_t roomId, uint32_t generation);

            /// @brief Takes the next network event, if any. Thread-safe.
            /// @return The event, or nullopt when there is none.
            std::optional<NetEvent> poll();

            /// @name Admin console commands
            /// The results are written to the server log.
            /// @{

            /// @brief Writes the traffic of the whole server.
            void showStats() const;
            /// @brief Writes the traffic of one player.
            /// @param username Account of the player.
            void showStats(const std::string &username);
            /// @brief Writes the open rooms.
            void printRooms();
            /// @brief Writes the seated players.
            void printPlayers();
            /// @brief Removes a player from its room (Kicked), the account can log in again.
            /// @param username Account of the player.
            void kick(const std::string &username);
            /// @brief Bans an account and removes it from its room (Kicked, Banned).
            /// @param username Account to ban.
            void ban(const std::string &username);
            /// @brief Lifts the ban of an account.
            /// @param username Account to unban.
            void unban(const std::string &username);
            /// @brief Sends a server announcement to every room.
            /// @param text The line.
            void say(const std::string &text);
            /// @brief Writes the best scores.
            void printScores();
            /// @}

            /**
             * @brief Keeps the score of a finished game if it is a record of the
             * account, and announces it in the chat of the player's room.
             *
             * Called by the rooms (any thread): the accounts are only used by the
             * network thread. The score is computed by the server, never sent by a client.
             *
             * @param username Account of the player.
             * @param score Score of the game.
             */
            void submitScore(const std::string &username, uint32_t score);

            /**
             * @brief Sends a message to one player of a room. Thread-safe.
             *
             * @tparam Msg Message class.
             * @param roomId Id of the room.
             * @param generation Generation of the sender room: the message is dropped if the room was closed since.
             * @param playerId Seat of the player.
             * @param msg The message.
             */
            template <typename Msg>
            void sendTo(uint32_t roomId, uint32_t generation, uint8_t playerId, const Msg &msg)
            {
                protocol::BinaryWriter writer;
                msg.serialize(writer);

                this->postSend(roomId, generation, playerId, Msg::opcode, writer.getData());
            }

            /**
             * @brief Sends a message to every player of a room. Thread-safe.
             *
             * @tparam Msg Message class.
             * @param roomId Id of the room.
             * @param generation Generation of the sender room: the message is dropped if the room was closed since.
             * @param msg The message.
             */
            template <typename Msg>
            void broadcast(uint32_t roomId, uint32_t generation, const Msg &msg)
            {
                protocol::BinaryWriter writer;
                msg.serialize(writer);

                this->postSend(roomId, generation, std::nullopt, Msg::opcode, writer.getData());
            }

        private:
            class Traffic {
                public:
                    uint64_t packetsSent = 0;
                    uint64_t bytesSent = 0;
                    uint64_t packetsReceived = 0;
                    uint64_t bytesReceived = 0;
            };

            class ClientSession {
                public:
                    net::UdpSocket::Endpoint endpoint;
                    std::chrono::steady_clock::time_point lastSeen;
                    std::chrono::steady_clock::time_point lastChatTime{};
                    uint32_t sendSequence = 0;
                    net::SequenceFilter received{};   // duplicates and late states dropped
                    net::ReliableSender pending{};    // reliable packets waiting for their Ack
                    std::string username{};
                    Traffic traffic{};
                    Traffic lastSample{};
                    std::chrono::steady_clock::time_point connectedAt{};
                    std::chrono::steady_clock::time_point windowStart{};
                    uint32_t packetsInWindow = 0;
                    uint32_t droppedInWindow = 0;
            };

            class LoginEntry {
                public:
                    std::string username;
                    net::UdpSocket::Endpoint endpoint;
                    std::chrono::steady_clock::time_point loginTime;
            };

            // An open room: (generation, seats of its players).
            using Room = std::pair<uint32_t, std::array<std::optional<ClientSession>, protocol::MAX_PLAYERS>>;

            // Where a client sits: (roomId, playerId).
            using Seat = std::pair<uint32_t, uint8_t>;

            void onReceive(const uint8_t *data, std::size_t size, const net::UdpSocket::Endpoint &from);
            void handleAuth(const net::UdpSocket::Endpoint &from, protocol::OpCode opcode, const std::vector<uint8_t> &payload);
            void handleConnect(const net::UdpSocket::Endpoint &from, const protocol::ConnectMsg &msg);
            void handleSettings(const net::UdpSocket::Endpoint &from, protocol::OpCode opcode, const std::vector<uint8_t> &payload);
            void handleDisconnect(Seat seat, protocol::LeaveReason reason);
            void sendRoomList(const net::UdpSocket::Endpoint &to);
            void sendScoreboard(const net::UdpSocket::Endpoint &to);
            void scheduleTimeoutCheck();
            void checkTimeouts();
            void expireLogins();
            void scheduleResend();
            void resendPending();
            void scheduleSample();
            bool allowPacket(ClientSession &session);
            void sampleTraffic();

            std::map<uint64_t, LoginEntry>::iterator findLogin(const std::string &username);
            std::optional<Seat> findPlayer(const net::UdpSocket::Endpoint &endpoint) const;
            std::vector<Seat> findSeats(const std::string &username) const;
            std::variant<Seat, protocol::RefuseReason> findFreeSeat(uint32_t roomId, uint8_t level, const std::vector<uint16_t> &rules);
            std::optional<ClientSession> *session(Seat seat);
            bool acceptSequence(ClientSession &client, uint32_t sequence, protocol::OpCode opcode);
            void handleChat(Seat seat, const std::vector<uint8_t> &payload);
            void handleCheat(Seat seat, const std::vector<uint8_t> &payload);
            void handleVoice(Seat seat, const std::vector<uint8_t> &payload);

            std::vector<uint8_t> sendPacket(const net::UdpSocket::Endpoint &to, uint32_t sequence, protocol::OpCode opcode, const std::vector<uint8_t> &payload);
            void sendRaw(Seat seat, protocol::OpCode opcode, const std::vector<uint8_t> &payload);
            void notifyKicked(Seat seat, protocol::KickReason reason);
            void broadcastRaw(uint32_t roomId, protocol::OpCode opcode, const std::vector<uint8_t> &payload);
            NetEvent makeEvent(NetEvent::Type type, Seat seat) const;
            void postSend(uint32_t roomId, uint32_t generation, std::optional<uint8_t> playerId, protocol::OpCode opcode, std::vector<uint8_t> payload);

            asio::io_context _ctx;
            net::UdpSocket _socket;
            asio::steady_timer _timeoutTimer;
            asio::steady_timer _resendTimer;
            asio::steady_timer _sampleTimer;
            std::thread _thread;

            AccountStore _accounts;
            std::map<uint64_t, LoginEntry> _tokens;
            std::mt19937_64 _rng;

            std::map<uint32_t, Room> _rooms;
            std::map<uint32_t, uint8_t> _roomLevels;   // level of each open room, erased with it
            std::map<uint32_t, std::vector<uint16_t>> _roomRules;   // rules of each open room, erased with it
            rules::RuleSet _ruleSet;
            uint8_t _levelCount = 1;
            uint32_t _nextGeneration = 0;
            net::ThreadSafeQueue<NetEvent> _events;

            std::ofstream _statsFile;
            std::chrono::steady_clock::time_point _statsStart;
            std::chrono::steady_clock::time_point _lastSample;
            Traffic _lastTotal{};
    };
}
