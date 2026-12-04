/*
** Messages
** File description:
** Messages
*/

#pragma once

#include "BinaryReader.hpp"
#include "BinaryWriter.hpp"
#include "OpCode.hpp"
#include "Packet.hpp"
#include "ProtocolError.hpp"
#include <array>
#include <optional>
#include <algorithm>
#include <vector>

namespace rtype::protocol {
    constexpr uint8_t MAX_PLAYERS = 4;          ///< Seats of a room.
    constexpr uint32_t ANY_ROOM = 0xFFFFFFFF;   ///< Room id of a Connect that lets the server pick a room.
    constexpr uint32_t MAX_ROOMS = 32;          ///< Rooms a server runs at most.
    /// Levels are numbered from 0, in the order of the level list of the server (scenes/levels.json).
    constexpr uint8_t MAX_LEVELS = 16;
    /// Rules of a room (rules.json) a Connect can carry, one value each, in the order of the file.
    constexpr std::size_t MAX_RULES = 16;
    /// Difficulties (rules.json "presets") a RoomInfo can name; above: CUSTOM_RULES.
    constexpr uint8_t MAX_PRESETS = 16;
    /// RoomInfo::preset of a room whose rules are none of the presets.
    constexpr uint8_t CUSTOM_RULES = 0xFF;
    constexpr std::size_t MIN_USERNAME_LENGTH = 3;   ///< Shortest account name.
    constexpr std::size_t MAX_USERNAME_LENGTH = 16;  ///< Longest account name.
    constexpr std::size_t MAX_PASSWORD_LENGTH = 64;  ///< Longest password.
    constexpr std::size_t MIN_PASSWORD_LENGTH = 8;   ///< Shortest password.
    constexpr std::size_t MAX_VOICE_BYTES = 600;   ///< Bound on one Opus frame (about 60 bytes at 24 kbit/s).

    /// @brief Tells whether a character can be part of an account name.
    /// @param c The character.
    /// @return true for a letter, a digit, '_' or '-'.
    constexpr bool isValidUsernameChar(char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    }
    /// @brief Tells whether a character can be part of a password.
    /// @param c The character.
    /// @return true for a printable ASCII character.
    constexpr bool isValidPasswordChar(char c)
    {
        return c >= ' ' && c <= '~';
    }
    constexpr std::size_t MAX_CHAT_LENGTH = 128;   ///< Longest chat line.
    /// @brief Tells whether a character can be part of a chat line.
    /// @param c The character.
    /// @return true for a printable ASCII character.
    constexpr bool isValidChatChar(char c)
    {
        return c >= ' ' && c <= '~';
    }
    /// @brief Tells whether a chat line can be sent.
    /// @param text The line.
    /// @return true if it is not empty, at most MAX_CHAT_LENGTH long and printable.
    inline bool isValidChatText(const std::string &text)
    {
        if (text.empty() || text.size() > MAX_CHAT_LENGTH)
            return false;
        for (char c : text)
            if (!isValidChatChar(c))
                return false;
        return true;
    }
    /**
     * @brief An empty name is a server announcement, otherwise a player name
     * (MIN_USERNAME_LENGTH to MAX_USERNAME_LENGTH valid characters).
     *
     * @param username Name of the author of a chat line.
     * @return true if the name is valid.
     */
    inline bool isValidChatUsername(const std::string &username)
    {
        if (username.empty())
            return true;
        if (username.size() < MIN_USERNAME_LENGTH || username.size() > MAX_USERNAME_LENGTH)
            return false;
        return std::all_of(username.begin(), username.end(), isValidUsernameChar);
    }

    /**
     * @brief Base of every message: gives it its opcode and, for the messages
     * without payload, an empty serialize() and deserialize().
     *
     * A message with a payload declares its own serialize(BinaryWriter &) and
     * static deserialize(BinaryReader &), which hide the ones below.
     *
     * @tparam Msg The message class itself.
     * @tparam Op Opcode of the message.
     */
    template <typename Msg, OpCode Op>
    class AMessage {
        public:
            static constexpr OpCode opcode = Op;   ///< Opcode of the message.

            /// @brief Opcode of the message.
            /// @return Op.
            OpCode getOpCode() const { return opcode; }
            /// @brief Writes nothing: the message has no payload.
            void serialize(BinaryWriter &) const {}
            /// @brief Reads nothing: the message has no payload.
            /// @return A default message.
            static Msg deserialize(BinaryReader &) { return Msg(); }

        protected:
            /// @brief Only the messages build an AMessage.
            AMessage() = default;
            /// @brief Not virtual: a message is never deleted through its base.
            ~AMessage() = default;
            /// @brief Copies a message.
            AMessage(const AMessage &) = default;
            /// @brief Moves a message.
            AMessage(AMessage &&) = default;
            /// @brief Copies a message.
            /// @return This message.
            AMessage &operator=(const AMessage &) = default;
            /// @brief Moves a message.
            /// @return This message.
            AMessage &operator=(AMessage &&) = default;
    };

    /// @brief Client to server: asks for a seat in a room (reliable by retry).
    class ConnectMsg : public AMessage<ConnectMsg, OpCode::Connect> {
        public:
            /// @brief Builds a message with the default values.
            ConnectMsg() = default;
            /// @brief Builds a Connect.
            /// @param roomId Room asked, or ANY_ROOM.
            /// @param level Level of the room if this connection opens it.
            /// @param rules Rules of the room if this connection opens it (empty: the defaults).
            explicit ConnectMsg(uint32_t roomId, uint8_t level = 0, std::vector<uint16_t> rules = {})
                : roomId(roomId), level(level), rules(std::move(rules)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static ConnectMsg deserialize(BinaryReader &r);

            uint32_t roomId = ANY_ROOM;   ///< Room asked, or ANY_ROOM to let the server pick one.
            uint8_t level = 0;   ///< Level of the room if this connection opens it; ignored for an open room.
            uint64_t token = 0;  ///< Token of the last AuthResult (Ok): proves that the client logged in.
            /// Rules of the room if this connection opens it, one value per rule of rules.json, at most MAX_RULES;
            /// the server replaces a missing or wrong value by its default. Ignored for an open room.
            std::vector<uint16_t> rules;
    };

    /// @brief Client to server: leaves the room cleanly.
    class DisconnectMsg : public AMessage<DisconnectMsg, OpCode::Disconnect> {};

    /// @brief Both ways: keeps the session alive when nothing else is sent.
    class HeartbeatMsg : public AMessage<HeartbeatMsg, OpCode::Heartbeat> {};

    /// @brief Server to client: the seat is given.
    class ConnectAckMsg : public AMessage<ConnectAckMsg, OpCode::ConnectAck> {
        public:
            /// @brief Builds a message with the default values.
            ConnectAckMsg() = default;
            /// @brief Builds a ConnectAck.
            /// @param roomId Room joined.
            /// @param playerId Seat of the player in the room.
            /// @param level Level played in the room.
            ConnectAckMsg(uint32_t roomId, uint8_t playerId, uint8_t level = 0) : roomId(roomId), playerId(playerId), level(level) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static ConnectAckMsg deserialize(BinaryReader &r);

            uint32_t roomId = 0;   ///< Room joined.
            uint8_t playerId = 0;  ///< Seat of the player in the room (0 to MAX_PLAYERS - 1).
            uint8_t level = 0;   ///< Level played in the room: the client enters its scene.
    };

    /// @brief Why a Connect is refused.
    enum class RefuseReason : uint8_t {
        RoomFull = 0,      ///< The requested room has no free slot.
        InvalidRoom = 1,   ///< The requested room id is out of range.
        ServerFull = 2,    ///< Every room is open and full.
        NotAuthenticated = 3,///< The client must log in or register first.
        InvalidLevel = 4,  ///< The level asked for a new room is not in the level list of the server.
        Count              ///< Number of reasons (not sent).
    };

    /// @brief Server to client: no seat is given, and why.
    class ConnectRefusedMsg : public AMessage<ConnectRefusedMsg, OpCode::ConnectRefused> {
        public:
            /// @brief Builds a message with the default values.
            ConnectRefusedMsg() = default;
            /// @brief Builds a ConnectRefused.
            /// @param reason Why the seat is refused.
            explicit ConnectRefusedMsg(RefuseReason reason) : reason(reason) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static ConnectRefusedMsg deserialize(BinaryReader &r);

            RefuseReason reason = RefuseReason::RoomFull;   ///< Why the seat is refused.
    };

    /// @brief Client to server: asks for the open rooms (no need to be connected).
    class RoomListRequestMsg : public AMessage<RoomListRequestMsg, OpCode::RoomListRequest> {};

    /// An open room of the RoomList.
    class RoomInfo {
        public:
            /// @brief Compares two rooms field by field.
            /// @return true if every field is equal.
            bool operator==(const RoomInfo &) const = default;

            uint32_t roomId = 0;   ///< Id of the room.
            uint8_t players = 0;   ///< Number of players in it.
            uint8_t level = 0;     ///< Level played in it.
            uint8_t preset = 0;    ///< Difficulty of its rules (index in rules.json "presets"), or CUSTOM_RULES.
    };

    constexpr std::size_t ROOM_INFO_SIZE = 7;   ///< Bytes of one RoomInfo in a RoomList.

    /// @brief Server to client: the open rooms and their player count.
    class RoomListMsg : public AMessage<RoomListMsg, OpCode::RoomList> {
        public:
            /// @brief Builds a message with the default values.
            RoomListMsg() = default;
            /// @brief Builds a RoomList.
            /// @param rooms The open rooms.
            explicit RoomListMsg(std::vector<RoomInfo> rooms) : rooms(std::move(rooms)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static RoomListMsg deserialize(BinaryReader &r);

            std::vector<RoomInfo> rooms;   ///< The open rooms.
    };

    /// @brief Bits of PlayerInputMsg::keys, set while the key is held.
    enum InputKey : uint8_t {
        KEY_UP = 1 << 0,     ///< Move up.
        KEY_DOWN = 1 << 1,   ///< Move down.
        KEY_LEFT = 1 << 2,   ///< Move left.
        KEY_RIGHT = 1 << 3,  ///< Move right.
        KEY_SHOOT = 1 << 4,  ///< Shoot.
        KEY_PAUSE = 1 << 5,   ///< Not a key: set while the player has the pause screen open, the room stops.
    };

    /// Every valid bit of PlayerInputMsg::keys; a packet with another bit set is malformed.
    constexpr uint8_t ALL_KEYS_MASK = KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_SHOOT | KEY_PAUSE;

    /// @brief Client to server: the keys held by the player, sent every frame.
    class PlayerInputMsg : public AMessage<PlayerInputMsg, OpCode::PlayerInput> {
        public:
            /// @brief Builds a message with the default values.
            PlayerInputMsg() = default;
            /// @brief Builds a PlayerInput.
            /// @param tick Counter of the client.
            /// @param keys InputKey bits of the keys held.
            PlayerInputMsg(uint32_t tick, uint8_t keys) : tick(tick), keys(keys) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static PlayerInputMsg deserialize(BinaryReader &r);

            uint32_t tick = 0;   ///< Counter of the client, +1 per PlayerInput sent (the server orders by sequence).
            uint8_t keys = 0;    ///< InputKey bits of the keys held.
    };

    /// Kind of an entity: its position in the entity list (entities.json), the same file on both sides.
    using EntityKind = uint8_t;

    /// @brief Server to client (reliable): an entity appears.
    class EntitySpawnMsg : public AMessage<EntitySpawnMsg, OpCode::EntitySpawn> {
        public:
            /// @brief Builds a message with the default values.
            EntitySpawnMsg() = default;
            /// @brief Builds an EntitySpawn.
            /// @param entityId Id of the entity in the room.
            /// @param kind Kind of the entity.
            /// @param x Horizontal position.
            /// @param y Vertical position.
            EntitySpawnMsg(uint32_t entityId, EntityKind kind, float x, float y)
                : entityId(entityId), kind(kind), x(x), y(y) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static EntitySpawnMsg deserialize(BinaryReader &r);

            uint32_t entityId = 0; ///< Id of the entity in the room.
            EntityKind kind = 0;   ///< A kind the receiver does not know is not shown.
            float x = 0.f;         ///< Horizontal position.
            float y = 0.f;         ///< Vertical position.
    };

    /// @brief Server to client (reliable): an entity disappears.
    class EntityDestroyMsg : public AMessage<EntityDestroyMsg, OpCode::EntityDestroy> {
        public:
            /// @brief Builds a message with the default values.
            EntityDestroyMsg() = default;
            /// @brief Builds an EntityDestroy.
            /// @param entityId Id of the entity.
            explicit EntityDestroyMsg(uint32_t entityId) : entityId(entityId) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static EntityDestroyMsg deserialize(BinaryReader &r);

            uint32_t entityId = 0;   ///< Id of the entity.
    };

    /// @brief Client to server: acknowledges a reliable packet.
    class AckMsg : public AMessage<AckMsg, OpCode::Ack> {
        public:
            /// @brief Builds a message with the default values.
            AckMsg() = default;
            /// @brief Builds an Ack.
            /// @param sequence Sequence of the reliable packet acknowledged.
            explicit AckMsg(uint32_t sequence) : sequence(sequence) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static AckMsg deserialize(BinaryReader &r);

            uint32_t sequence = 0;   ///< Sequence of the reliable packet acknowledged (not of the Ack itself).
    };

    /// @brief Why a player left.
    enum class LeaveReason : uint8_t {
        Quit = 0,     ///< Sent a Disconnect, or was removed by the server (kick, ban, end of the game).
        Timeout = 1,  ///< Sent nothing for too long (crash, lost connection).
        Count         ///< Number of reasons (not sent).
    };

    /// @brief Server to client (reliable): a player left the room.
    class PlayerLeftMsg : public AMessage<PlayerLeftMsg, OpCode::PlayerLeft> {
        public:
            /// @brief Builds a message with the default values.
            PlayerLeftMsg() = default;
            /// @brief Builds a PlayerLeft.
            /// @param playerId Seat of the player who left.
            /// @param reason Why the player left.
            PlayerLeftMsg(uint8_t playerId, LeaveReason reason) : playerId(playerId), reason(reason) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static PlayerLeftMsg deserialize(BinaryReader &r);

            uint8_t playerId = 0;                    ///< Seat of the player who left.
            LeaveReason reason = LeaveReason::Quit;  ///< Why the player left.
    };

    /// @brief Why a client is removed from its room.
    enum class KickReason : uint8_t {
        Kicked = 0,   ///< Removed by the admin console, the account can log in again.
        Banned = 1,   ///< The account is banned, it cannot log in anymore.
        Finished = 2, ///< The last level is beaten: the game is won and the room closed.
        Count         ///< Number of reasons (not sent).
    };

    /**
     * @brief Sent to the removed client only, out of its session: the server
     * forgets it right after, the other players get a PlayerLeft.
     */
    class KickedMsg : public AMessage<KickedMsg, OpCode::Kicked> {
        public:
            /// @brief Builds a message with the default values.
            KickedMsg() = default;
            /// @brief Builds a Kicked.
            /// @param reason Why the client is removed.
            explicit KickedMsg(KickReason reason) : reason(reason) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static KickedMsg deserialize(BinaryReader &r);

            KickReason reason = KickReason::Kicked;   ///< Why the client is removed.
    };

    /// The room goes on with another level (the boss of the last one is beaten).
    class LevelChangeMsg : public AMessage<LevelChangeMsg, OpCode::LevelChange> {
        public:
            /// @brief Builds a message with the default values.
            LevelChangeMsg() = default;
            /// @brief Builds a LevelChange.
            /// @param level Number of the new level.
            explicit LevelChangeMsg(uint8_t level) : level(level) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static LevelChangeMsg deserialize(BinaryReader &r);

            uint8_t level = 0;   ///< Number of the level in the level list, below MAX_LEVELS.
    };

    /// Name, lives and score of one connected player.
    class PlayerStatus {
    public:
        uint8_t playerId = 0;   ///< Seat of the player.
        uint8_t lives = 0;      ///< Lives left.
        uint32_t score = 0;     ///< Score of the game.
        std::string username;   ///< Account name.
        bool paused = false;   ///< Has the pause screen open: the whole room is stopped.

        /// @brief Compares two statuses field by field.
        /// @return true if every field is equal.
        bool operator==(const PlayerStatus &) const = default;
    };

    /**
     * @brief State of the game shown to the players: one entry per connected
     * player and whether the game is over. Sent when it changes and again
     * every GAME_STATUS_RESEND_TICKS, since it is not acknowledged.
     */
    class GameStatusMsg : public AMessage<GameStatusMsg, OpCode::GameStatus> {
        public:
            /// @brief Builds a message with the default values.
            GameStatusMsg() = default;

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static GameStatusMsg deserialize(BinaryReader &r);

            /// @brief Compares two statuses (not defaulted: AMessage, the base, has no operator==).
            /// @param other Status to compare with.
            /// @return true if gameOver, players and boss are equal.
            bool operator==(const GameStatusMsg &other) const
            {
                return gameOver == other.gameOver && players == other.players && boss == other.boss;
            }

            bool gameOver = false;              ///< Every player is out of lives.
            std::vector<PlayerStatus> players;  ///< One entry per connected player.
            uint8_t boss = 0;   ///< Life of the boss in percent (1 to 100), 0 without a boss: its bar.
    };

    constexpr uint32_t GAME_STATUS_RESEND_TICKS = 60;   ///< Ticks between two GameStatus without change (once per second at 60 Hz).

    /// @brief Position of one entity in an EntityUpdate.
    class EntityState {
    public:
        uint32_t entityId = 0;   ///< Id of the entity in the room.
        float x = 0.f;           ///< Horizontal position.
        float y = 0.f;           ///< Vertical position.
    };

    constexpr std::size_t ENTITY_STATE_SIZE = 12;   ///< Bytes of one EntityState.

    /// Entities in one EntityUpdate at most; more are split over several packets.
    constexpr std::size_t MAX_ENTITIES_PER_UPDATE = (MAX_PAYLOAD_SIZE - 6) / ENTITY_STATE_SIZE;
    constexpr uint32_t SNAPSHOT_INTERVAL_TICKS = 2;   ///< Ticks between two EntityUpdate (30 per second at 60 Hz).

    /// @brief Server to client: positions of the living entities, every SNAPSHOT_INTERVAL_TICKS ticks.
    class EntityUpdateMsg : public AMessage<EntityUpdateMsg, OpCode::EntityUpdate> {
        public:
            /// @brief Builds a message with the default values.
            EntityUpdateMsg() = default;
            /// @brief Builds an EntityUpdate.
            /// @param entities Positions to send.
            explicit EntityUpdateMsg(std::vector<EntityState> entities) : entities(std::move(entities)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static EntityUpdateMsg deserialize(BinaryReader &r);

            uint32_t serverTick = 0;            ///< Tick of the room that produced these positions (for interpolation).
            std::vector<EntityState> entities;  ///< Positions, at most MAX_ENTITIES_PER_UPDATE.
    };

    constexpr std::size_t ENTITY_SPAWN_SIZE = 13;   ///< Bytes of one entity in a WorldSync (u32 id, u8 kind, f32 x, f32 y).

    /// Entities in one WorldSync at most; more are split over several chunks.
    constexpr std::size_t MAX_ENTITIES_PER_SYNC = (MAX_PAYLOAD_SIZE - 8) / ENTITY_SPAWN_SIZE;
    constexpr uint32_t WORLD_SYNC_INTERVAL_TICKS = 300;   ///< Ticks between two WorldSync (every 5 seconds at 60 Hz).

    /**
     * @brief Server to client: every living entity of the room, every WORLD_SYNC_INTERVAL_TICKS.
     *
     * Not reliable: a sync with a lost chunk is dropped, the next one comes WORLD_SYNC_INTERVAL_TICKS later.
     * The client compares it with its entities and fixes a spawn or a destroy it missed.
     */
    class WorldSyncMsg : public AMessage<WorldSyncMsg, OpCode::WorldSync> {
        public:
            /// @brief Builds a message with the default values.
            WorldSyncMsg() = default;

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            /// @throws ProtocolError If there are too many entities or the chunk index is out of range.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static WorldSyncMsg deserialize(BinaryReader &r);

            uint32_t serverTick = 0;              ///< Tick of the room that produced the sync: the same in all its chunks.
            uint8_t chunkIndex = 0;               ///< Position of this chunk in the sync (0 to chunkCount - 1).
            uint8_t chunkCount = 1;               ///< Chunks of the sync (1 at least, even without any entity).
            std::vector<EntitySpawnMsg> entities; ///< Entities of this chunk, at most MAX_ENTITIES_PER_SYNC.
    };

    /// @brief Result of a Register or a Login.
    enum class AuthResult : uint8_t {
        Ok = 0,              ///< Logged in: the token is valid.
        WrongPassword = 1,   ///< Login: the password does not match.
        UnknownUser = 2,     ///< Login: no account has this name.
        NameTaken = 3,       ///< Register: an account already has this name.
        InvalidName = 4,     ///< The name is too short, too long or has a forbidden character.
        AlreadyLoggedIn = 5, ///< The account is in use by another client.
        InvalidPassword = 6, ///< The password is too short, too long or has a forbidden character.
        Banned = 7,          ///< The account is banned.
        Count                ///< Number of results (not sent).
    };

    /// @brief Server to client: result of a Register or a Login.
    class AuthResultMsg : public AMessage<AuthResultMsg, OpCode::AuthResult> {
        public:
            /// @brief Builds a message with the default values.
            AuthResultMsg() = default;
            /// @brief Builds an AuthResult.
            /// @param result Result of the attempt.
            explicit AuthResultMsg(AuthResult result) : result(result) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static AuthResultMsg deserialize(BinaryReader &r);

            uint64_t token = 0;                   ///< Proof of the login, carried by Connect (only with Ok).
            AuthResult result = AuthResult::Ok;   ///< Result of the attempt.
            bool admin = false;   ///< The account has the admin flag in the server database (only with Ok).
    };

    /// @brief Client to server: creates an account and logs in (reliable by retry).
    class RegisterMsg : public AMessage<RegisterMsg, OpCode::Register> {
        public:
            /// @brief Builds a message with the default values.
            RegisterMsg() = default;
            /// @brief Builds a Register.
            /// @param username Account name.
            /// @param password Password, sent in clear (see the security part of the RFC).
            RegisterMsg(std::string username, std::string password)
                : username(std::move(username)), password(std::move(password)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static RegisterMsg deserialize(BinaryReader &r);

            std::string username;   ///< Account name.
            std::string password;   ///< Password.
    };

    /// @brief Client to server: logs in with an existing account (reliable by retry).
    class LoginMsg : public AMessage<LoginMsg, OpCode::Login> {
        public:
            /// @brief Builds a message with the default values.
            LoginMsg() = default;
            /// @brief Builds a Login.
            /// @param username Account name.
            /// @param password Password, sent in clear (see the security part of the RFC).
            LoginMsg(std::string username, std::string password)
                : username(std::move(username)), password(std::move(password)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static LoginMsg deserialize(BinaryReader &r);

            std::string username;   ///< Account name.
            std::string password;   ///< Password.
    };

    /// @brief Client to server: a chat line for the players of its room.
    class ChatSendMsg : public AMessage<ChatSendMsg, OpCode::ChatSend> {
        public:
            /// @brief Builds a message with the default values.
            ChatSendMsg() = default;
            /// @brief Builds a ChatSend.
            /// @param text The line (isValidChatText()).
            explicit ChatSendMsg(std::string text) : text(std::move(text)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static ChatSendMsg deserialize(BinaryReader &r);

            std::string text;   ///< The line.
    };

    /// "<name> [args]": a cheat of scripts/cheats.py, only run for the admin accounts.
    class CheatSendMsg : public AMessage<CheatSendMsg, OpCode::CheatSend> {
        public:
            /// @brief Builds a message with the default values.
            CheatSendMsg() = default;
            /// @brief Builds a CheatSend.
            /// @param text The command, "<name> [args]".
            explicit CheatSendMsg(std::string text) : text(std::move(text)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static CheatSendMsg deserialize(BinaryReader &r);

            std::string text;   ///< The command, "<name> [args]".
    };

    /// @brief Server to client (reliable): a chat line of a player, or of the server when username is empty.
    class ChatMessageMsg : public AMessage<ChatMessageMsg, OpCode::ChatMessage> {
        public:
            /// @brief Builds a message with the default values.
            ChatMessageMsg() = default;
            /// @brief Builds a ChatMessage.
            /// @param username Author; empty for a server announcement.
            /// @param text The line.
            ChatMessageMsg(std::string username, std::string text)
                : username(std::move(username)), text(std::move(text)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static ChatMessageMsg deserialize(BinaryReader &r);

            std::string username;   ///< Author; empty for a server announcement.
            std::string text;       ///< The line.
    };

    /// @brief Client to server: asks for the best scores (no need to be connected).
    class ScoreboardRequestMsg : public AMessage<ScoreboardRequestMsg, OpCode::ScoreboardRequest> {};

    constexpr std::size_t MAX_SCOREBOARD_ENTRIES = 10;   ///< Scores in a Scoreboard at most.

    /// A best score: (username, score).
    using ScoreEntry = std::pair<std::string, uint32_t>;

    /**
     * @brief Best scores of the accounts, highest first. The scores are
     * computed by the server, a client never sends one.
     */
    class ScoreboardMsg : public AMessage<ScoreboardMsg, OpCode::Scoreboard> {
        public:
            /// @brief Builds a message with the default values.
            ScoreboardMsg() = default;
            /// @brief Builds a Scoreboard.
            /// @param entries Best scores, highest first.
            explicit ScoreboardMsg(std::vector<ScoreEntry> entries) : entries(std::move(entries)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static ScoreboardMsg deserialize(BinaryReader &r);

            std::vector<ScoreEntry> entries;   ///< Best scores, highest first, at most MAX_SCOREBOARD_ENTRIES.
    };

    constexpr uint8_t MAX_VOLUME = 100;            ///< Highest volume, in percent.
    constexpr uint16_t MIN_WINDOW_WIDTH = 640;     ///< Smallest window width.
    constexpr uint16_t MAX_WINDOW_WIDTH = 7680;    ///< Largest window width.
    constexpr uint16_t MIN_WINDOW_HEIGHT = 360;    ///< Smallest window height.
    constexpr uint16_t MAX_WINDOW_HEIGHT = 4320;   ///< Largest window height.
    constexpr uint8_t MAX_COLORBLIND = 3;        ///< 0 off, 1 protanopia, 2 deuteranopia, 3 tritanopia
    constexpr std::size_t CONTROL_KEYS = 6;      ///< move up, move down, move left, move right, shoot, talk
    constexpr uint16_t MAX_KEY_CODE = 1023;      ///< 0: the default key of the client

    /**
     * @brief Settings of a player, stored in its account by the server.
     *
     * The server only keeps them: the client applies them, and MUST limit the
     * window to the size of its screen (the account may come from a bigger one).
     * The key codes are those of the client (the Keyboard enum of the engine):
     * the server never reads them.
     */
    class Settings {
        public:
            /// @brief Compares two settings field by field.
            /// @return true if every field is equal.
            bool operator==(const Settings &) const = default;
            /// @brief Compares two settings field by field.
            /// @return true if a field differs.
            bool operator!=(const Settings &) const = default;

            uint8_t masterVolume = 100;   ///< percent
            uint8_t musicVolume = 50;     ///< percent
            uint8_t effectsVolume = 100;  ///< percent
            uint16_t width = 1280;        ///< Window width, MIN_WINDOW_WIDTH to MAX_WINDOW_WIDTH.
            uint16_t height = 720;        ///< Window height, MIN_WINDOW_HEIGHT to MAX_WINDOW_HEIGHT.
            bool fullscreen = false;      ///< Fullscreen instead of a window.
            uint8_t colorblind = 0;                              ///< 0 to MAX_COLORBLIND
            std::array<uint16_t, CONTROL_KEYS> keys{};           ///< 0 to MAX_KEY_CODE, 0: default key
            uint8_t voiceVolume = 100;    ///< percent, the voices of the other players
    };

    /// @brief Tells whether every value of the settings is in its range.
    /// @param settings Settings to check.
    /// @return true if they can be stored.
    inline bool isValidSettings(const Settings &settings)
    {
        if (settings.colorblind > MAX_COLORBLIND)
            return false;
        for (uint16_t key : settings.keys)
            if (key > MAX_KEY_CODE)
                return false;
        return settings.masterVolume <= MAX_VOLUME && settings.musicVolume <= MAX_VOLUME
            && settings.effectsVolume <= MAX_VOLUME && settings.voiceVolume <= MAX_VOLUME
            && settings.width >= MIN_WINDOW_WIDTH && settings.width <= MAX_WINDOW_WIDTH
            && settings.height >= MIN_WINDOW_HEIGHT && settings.height <= MAX_WINDOW_HEIGHT;
    }

    /// @brief Client to server: asks for the settings stored in its account (reliable by retry).
    class SettingsRequestMsg : public AMessage<SettingsRequestMsg, OpCode::SettingsRequest> {
        public:
            /// @brief Builds a message with the default values.
            SettingsRequestMsg() = default;
            /// @brief Builds a SettingsRequest.
            /// @param token Token of the account.
            explicit SettingsRequestMsg(uint64_t token) : token(token) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static SettingsRequestMsg deserialize(BinaryReader &r);

            uint64_t token = 0;   ///< Token of the account.
    };

    /// @brief Client to server: stores its settings in its account (reliable by retry).
    class SettingsSaveMsg : public AMessage<SettingsSaveMsg, OpCode::SettingsSave> {
        public:
            /// @brief Builds a message with the default values.
            SettingsSaveMsg() = default;
            /// @brief Builds a SettingsSave.
            /// @param token Token of the account.
            /// @param settings Settings to store.
            SettingsSaveMsg(uint64_t token, const Settings &settings) : token(token), settings(settings) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static SettingsSaveMsg deserialize(BinaryReader &r);

            uint64_t token = 0;   ///< Token of the account.
            Settings settings;    ///< Settings to store.
    };

    /**
     * @brief Answer to SettingsRequest and SettingsSave: the settings stored
     * in the account, nullopt if the account never saved any.
     */
    class SettingsMsg : public AMessage<SettingsMsg, OpCode::Settings> {
        public:
            /// @brief Builds a message with the default values.
            SettingsMsg() = default;
            /// @brief Builds a Settings.
            /// @param settings Settings of the account, nullopt if it never saved any.
            explicit SettingsMsg(std::optional<Settings> settings) : settings(settings) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static SettingsMsg deserialize(BinaryReader &r);

            std::optional<Settings> settings;   ///< Settings of the account, nullopt if it never saved any.
    };

    /**
     * @brief Client to server: 20 ms of the voice of the player (one Opus frame).
     */
    class VoiceSendMsg : public AMessage<VoiceSendMsg, OpCode::VoiceSend> {
        public:
            /// @brief Builds a message with the default values.
            VoiceSendMsg() = default;
            /// @brief Builds a VoiceSend.
            /// @param data One Opus frame, at most MAX_VOICE_BYTES.
            explicit VoiceSendMsg(std::vector<uint8_t> data) : data(std::move(data)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static VoiceSendMsg deserialize(BinaryReader &r);

            std::vector<uint8_t> data;   ///< One Opus frame.
    };

    /**
     * @brief Server to client: the voice of a player, relayed to the others of its room.
     */
    class VoiceFrameMsg : public AMessage<VoiceFrameMsg, OpCode::VoiceFrame> {
        public:
            /// @brief Builds a message with the default values.
            VoiceFrameMsg() = default;
            /// @brief Builds a VoiceFrame.
            /// @param playerId Who is talking.
            /// @param data One Opus frame, at most MAX_VOICE_BYTES.
            VoiceFrameMsg(uint8_t playerId, std::vector<uint8_t> data) : playerId(playerId), data(std::move(data)) {}

            /// @brief Writes the payload.
            /// @param w Writer receiving the bytes.
            void serialize(BinaryWriter &w) const;
            /// @brief Reads a payload.
            /// @param r Reader over the payload.
            /// @return The message read.
            /// @throws ProtocolError If the payload is malformed.
            static VoiceFrameMsg deserialize(BinaryReader &r);

            uint8_t playerId = 0;        ///< Who is talking.
            std::vector<uint8_t> data;   ///< One Opus frame.
    };

    /**
     * @brief Decodes a payload as a Msg.
     *
     * @tparam Msg Message class expected.
     * @param opcode Opcode read in the packet header.
     * @param payload Bytes after the header.
     * @return The message, or std::nullopt if the opcode is not the one of Msg
     * or the payload is malformed.
     */
    template <typename Msg>
    std::optional<Msg> decode(OpCode opcode, const std::vector<uint8_t> &payload)
    {
        if (opcode != Msg::opcode)
            return std::nullopt;

        try {
            BinaryReader reader(payload.data(), payload.size());
            Msg msg = Msg::deserialize(reader);
            reader.expectEnd();
            return msg;
        } catch (const ProtocolError &) {
            return std::nullopt;
        }
    }
}
