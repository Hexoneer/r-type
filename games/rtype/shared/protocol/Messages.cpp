/*
** Messages
** File description:
** Messages
*/

#include "Messages.hpp"
#include "ProtocolError.hpp"
#include <algorithm>

namespace rtype::protocol {
    namespace {
        /**
         * @brief Checks the credentials shared by RegisterMsg and LoginMsg.
         *
         * @throw ProtocolError if the username or the password is invalid.
         */
        void checkCredentials(const std::string &username, const std::string &password)
        {
            if (username.size() > MAX_USERNAME_LENGTH)
                throw ProtocolError("Username too long");
            if (username.size() < MIN_USERNAME_LENGTH)
                throw ProtocolError("Username too short");
            if (!std::all_of(username.begin(), username.end(), isValidUsernameChar))
                throw ProtocolError("Invalid character in username");
            if (password.size() > MAX_PASSWORD_LENGTH)
                throw ProtocolError("Password too long");
            if (password.size() < MIN_PASSWORD_LENGTH)
                throw ProtocolError("Password too short");
            if (!std::all_of(password.begin(), password.end(), isValidPasswordChar))
                throw ProtocolError("Invalid character in password");
        }

        void writeCredentials(BinaryWriter &w, const std::string &username, const std::string &password)
        {
            checkCredentials(username, password);
            w.writeString(username);
            w.writeString(password);
        }

        void readCredentials(BinaryReader &r, std::string &username, std::string &password)
        {
            username = r.readString(MAX_USERNAME_LENGTH);
            password = r.readString(MAX_PASSWORD_LENGTH);
            checkCredentials(username, password);
        }

        bool isValidUsername(const std::string &username)
        {
            return username.size() >= MIN_USERNAME_LENGTH && username.size() <= MAX_USERNAME_LENGTH
                && std::all_of(username.begin(), username.end(), isValidUsernameChar);
        }

        void writeSettings(BinaryWriter &w, const Settings &settings)
        {
            if (!isValidSettings(settings))
                throw ProtocolError("Invalid settings");
            w.writeU8(settings.masterVolume);
            w.writeU8(settings.musicVolume);
            w.writeU8(settings.effectsVolume);
            w.writeU16(settings.width);
            w.writeU16(settings.height);
            w.writeU8(settings.fullscreen ? 1 : 0);
            w.writeU8(settings.colorblind);
            for (uint16_t key : settings.keys)
                w.writeU16(key);
            w.writeU8(settings.voiceVolume);
        }

        Settings readSettings(BinaryReader &r)
        {
            Settings settings;

            settings.masterVolume = r.readU8();
            settings.musicVolume = r.readU8();
            settings.effectsVolume = r.readU8();
            settings.width = r.readU16();
            settings.height = r.readU16();
            uint8_t rawFullscreen = r.readU8();
            if (rawFullscreen > 1)
                throw ProtocolError("Invalid fullscreen flag in settings");
            settings.fullscreen = rawFullscreen == 1;
            settings.colorblind = r.readU8();
            for (uint16_t &key : settings.keys)
                key = r.readU16();
            settings.voiceVolume = r.readU8();
            if (!isValidSettings(settings))
                throw ProtocolError("Invalid settings");
            return settings;
        }

        /**
         * @throw ProtocolError if the text is not a valid chat line.
         */
        void checkChatText(const std::string &text)
        {
            if (!isValidChatText(text))
                throw ProtocolError("Invalid chat text");
        }

        void writeVoice(BinaryWriter &w, const std::vector<uint8_t> &data)
        {
            if (data.empty() || data.size() > MAX_VOICE_BYTES)
                throw ProtocolError("Invalid voice frame size");
            w.writeU16(static_cast<uint16_t>(data.size()));
            w.writeBytes(data);
        }

        std::vector<uint8_t> readVoice(BinaryReader &r)
        {
            uint16_t size = r.readU16();
            if (size == 0 || size > MAX_VOICE_BYTES)
                throw ProtocolError("Invalid voice frame size");
            return r.readBytes(size);
        }
    }

    void ConnectMsg::serialize(BinaryWriter &w) const
    {
        if (level >= MAX_LEVELS)
            throw ProtocolError("Invalid level in ConnectMsg");
        w.writeU32(roomId);
        w.writeU8(level);
        w.writeU64(token);
        if (rules.size() > MAX_RULES)
            throw ProtocolError("Too many rules in ConnectMsg");
        w.writeU8(static_cast<uint8_t>(rules.size()));
        for (uint16_t value : rules)
            w.writeU16(value);
    }

    ConnectMsg ConnectMsg::deserialize(BinaryReader &r)
    {
        ConnectMsg msg;
        msg.roomId = r.readU32();
        msg.level = r.readU8();
        if (msg.level >= MAX_LEVELS)
            throw ProtocolError("Invalid level in ConnectMsg");
        msg.token = r.readU64();
        const uint8_t count = r.readU8();
        if (count > MAX_RULES)
            throw ProtocolError("Too many rules in ConnectMsg");
        if (static_cast<std::size_t>(count) * 2 > r.remaining())
            throw ProtocolError("ConnectMsg rule count does not match payload size");
        for (uint8_t i = 0; i < count; ++i)
            msg.rules.push_back(r.readU16());
        return msg;
    }

    void RoomListMsg::serialize(BinaryWriter &w) const
    {
        if (rooms.size() > MAX_ROOMS)
            throw ProtocolError("Too many rooms in RoomListMsg");

        w.writeU8(static_cast<uint8_t>(rooms.size()));
        for (const auto &room : rooms) {
            if (room.level >= MAX_LEVELS)
                throw ProtocolError("Invalid level in RoomListMsg");
            w.writeU32(room.roomId);
            w.writeU8(room.players);
            w.writeU8(room.level);
            w.writeU8(room.preset);
        }
    }

    RoomListMsg RoomListMsg::deserialize(BinaryReader &r)
    {
        RoomListMsg msg;
        uint8_t count = r.readU8();

        if (count > MAX_ROOMS)
            throw ProtocolError("Too many rooms in RoomListMsg");
        if (static_cast<std::size_t>(count) * ROOM_INFO_SIZE > r.remaining())
            throw ProtocolError("RoomListMsg count does not match payload size");

        msg.rooms.reserve(count);
        for (uint8_t i = 0; i < count; ++i) {
            RoomInfo room;
            room.roomId = r.readU32();
            room.players = r.readU8();
            room.level = r.readU8();
            room.preset = r.readU8();
            if (room.preset >= MAX_PRESETS && room.preset != CUSTOM_RULES)
                throw ProtocolError("Invalid preset in RoomListMsg");
            if (room.roomId >= MAX_ROOMS)
                throw ProtocolError("Invalid roomId in RoomListMsg");
            if (room.players > MAX_PLAYERS)
                throw ProtocolError("Invalid playerCount in RoomListMsg");
            if (room.level >= MAX_LEVELS)
                throw ProtocolError("Invalid level in RoomListMsg");
            msg.rooms.push_back(room);
        }
        return msg;
    }

    void PlayerInputMsg::serialize(BinaryWriter &w) const
    {
        w.writeU32(tick);
        w.writeU8(keys);
    }

    PlayerInputMsg PlayerInputMsg::deserialize(BinaryReader &r)
    {
        PlayerInputMsg msg;
        msg.tick = r.readU32();
        msg.keys = r.readU8();
        if ((msg.keys & ~ALL_KEYS_MASK) != 0)
            throw ProtocolError("Invalid keys in PlayerInputMsg");
        return msg;
    }

    void ConnectAckMsg::serialize(BinaryWriter &w) const
    {
        if (level >= MAX_LEVELS)
            throw ProtocolError("Invalid level in ConnectAckMsg");
        w.writeU32(roomId);
        w.writeU8(playerId);
        w.writeU8(level);
    }

    ConnectAckMsg ConnectAckMsg::deserialize(BinaryReader &r)
    {
        ConnectAckMsg msg;
        msg.roomId = r.readU32();
        msg.playerId = r.readU8();
        msg.level = r.readU8();
        if (msg.playerId >= MAX_PLAYERS)
            throw ProtocolError("Invalid playerId in ConnectAckMsg");
        if (msg.level >= MAX_LEVELS)
            throw ProtocolError("Invalid level in ConnectAckMsg");
        return msg;
    }

    void ConnectRefusedMsg::serialize(BinaryWriter &w) const
    {
        w.writeU8(static_cast<uint8_t>(reason));
    }

    ConnectRefusedMsg ConnectRefusedMsg::deserialize(BinaryReader &r)
    {
        ConnectRefusedMsg msg;

        uint8_t rawReason = r.readU8();
        if (rawReason >= static_cast<uint8_t>(RefuseReason::Count))
            throw ProtocolError("Invalid reason in ConnectRefusedMsg");
        msg.reason = static_cast<RefuseReason>(rawReason);
        return msg;
    }

    void EntitySpawnMsg::serialize(BinaryWriter &w) const
    {
        w.writeU32(entityId);
        w.writeU8(kind);
        w.writeFloat(x);
        w.writeFloat(y);
    }

    EntitySpawnMsg EntitySpawnMsg::deserialize(BinaryReader &r)
    {
        EntitySpawnMsg msg;
        msg.entityId = r.readU32();
        msg.kind = r.readU8();

        msg.x = r.readFloat();
        msg.y = r.readFloat();
        return msg;
    }

    void EntityDestroyMsg::serialize(BinaryWriter &w) const
    {
        w.writeU32(entityId);
    }

    EntityDestroyMsg EntityDestroyMsg::deserialize(BinaryReader &r)
    {
        EntityDestroyMsg msg;
        msg.entityId = r.readU32();
        return msg;
    }

    void AckMsg::serialize(BinaryWriter &w) const
    {
        w.writeU32(sequence);
    }

    AckMsg AckMsg::deserialize(BinaryReader &r)
    {
        AckMsg msg;
        msg.sequence = r.readU32();
        return msg;
    }

    void PlayerLeftMsg::serialize(BinaryWriter &w) const
    {
        w.writeU8(playerId);
        w.writeU8(static_cast<uint8_t>(reason));
    }

    PlayerLeftMsg PlayerLeftMsg::deserialize(BinaryReader &r)
    {
        PlayerLeftMsg msg;

        msg.playerId = r.readU8();
        if (msg.playerId >= MAX_PLAYERS)
            throw ProtocolError("Invalid playerId in PlayerLeftMsg");

        uint8_t rawReason = r.readU8();
        if (rawReason >= static_cast<uint8_t>(LeaveReason::Count))
            throw ProtocolError("Invalid reason in PlayerLeftMsg");
        msg.reason = static_cast<LeaveReason>(rawReason);

        return msg;
    }

    void GameStatusMsg::serialize(BinaryWriter &w) const
    {
        if (players.size() > MAX_PLAYERS)
            throw ProtocolError("Too many players in GameStatusMsg");
        w.writeU8(gameOver ? 1 : 0);
        w.writeU8(static_cast<uint8_t>(players.size()));
        for (const PlayerStatus &player : players) {
            w.writeU8(player.playerId);
            w.writeU8(player.lives);
            w.writeU32(player.score);
            w.writeU8(player.paused ? 1 : 0);
            w.writeString(player.username);
        }
        if (boss > 100)
            throw ProtocolError("Invalid boss life in GameStatusMsg");
        w.writeU8(boss);
    }

    GameStatusMsg GameStatusMsg::deserialize(BinaryReader &r)
    {
        GameStatusMsg msg;

        uint8_t rawGameOver = r.readU8();
        if (rawGameOver > 1)
            throw ProtocolError("Invalid game over flag in GameStatusMsg");
        msg.gameOver = rawGameOver == 1;

        uint8_t count = r.readU8();
        if (count > MAX_PLAYERS)
            throw ProtocolError("Too many players in GameStatusMsg");
        for (uint8_t i = 0; i < count; ++i) {
            PlayerStatus player;

            player.playerId = r.readU8();
            if (player.playerId >= MAX_PLAYERS)
                throw ProtocolError("Invalid playerId in GameStatusMsg");
            player.lives = r.readU8();
            player.score = r.readU32();
            uint8_t rawPaused = r.readU8();
            if (rawPaused > 1)
                throw ProtocolError("Invalid paused flag in GameStatusMsg");
            player.paused = rawPaused == 1;
            // Empty for a player without an account (tests); otherwise the rules of the accounts.
            player.username = r.readString(MAX_USERNAME_LENGTH);
            if (!std::all_of(player.username.begin(), player.username.end(), isValidUsernameChar))
                throw ProtocolError("Invalid username in GameStatusMsg");
            msg.players.push_back(player);
        }
        msg.boss = r.readU8();
        if (msg.boss > 100)
            throw ProtocolError("Invalid boss life in GameStatusMsg");
        return msg;
    }

    void KickedMsg::serialize(BinaryWriter &w) const
    {
        w.writeU8(static_cast<uint8_t>(reason));
    }

    void LevelChangeMsg::serialize(BinaryWriter &w) const
    {
        if (level >= MAX_LEVELS)
            throw ProtocolError("Invalid level in LevelChangeMsg");
        w.writeU8(level);
    }

    LevelChangeMsg LevelChangeMsg::deserialize(BinaryReader &r)
    {
        LevelChangeMsg msg;

        msg.level = r.readU8();
        if (msg.level >= MAX_LEVELS)
            throw ProtocolError("Invalid level in LevelChangeMsg");
        return msg;
    }

    KickedMsg KickedMsg::deserialize(BinaryReader &r)
    {
        KickedMsg msg;

        uint8_t rawReason = r.readU8();
        if (rawReason >= static_cast<uint8_t>(KickReason::Count))
            throw ProtocolError("Invalid reason in KickedMsg");
        msg.reason = static_cast<KickReason>(rawReason);
        return msg;
    }

    void EntityUpdateMsg::serialize(BinaryWriter &w) const
    {
        if (entities.size() > MAX_ENTITIES_PER_UPDATE)
            throw ProtocolError("Too many entities in EntityUpdateMsg");

        w.writeU32(serverTick);
        w.writeU16(static_cast<uint16_t>(entities.size()));
        for (const auto &entity : entities) {
            w.writeU32(entity.entityId);
            w.writeFloat(entity.x);
            w.writeFloat(entity.y);
        }
    }

    EntityUpdateMsg EntityUpdateMsg::deserialize(BinaryReader &r)
    {
        EntityUpdateMsg msg;
        msg.serverTick = r.readU32();
        uint16_t count = r.readU16();

        if (count > MAX_ENTITIES_PER_UPDATE)
            throw ProtocolError("Too many entities in EntityUpdateMsg");
        if (static_cast<std::size_t>(count) * ENTITY_STATE_SIZE > r.remaining())
            throw ProtocolError("EntityUpdateMsg count does not match payload size");

        msg.entities.reserve(count);
        for (uint16_t i = 0; i < count; ++i) {
            EntityState entity;
            entity.entityId = r.readU32();
            entity.x = r.readFloat();
            entity.y = r.readFloat();
            msg.entities.push_back(entity);
        }
        return msg;
    }

    void WorldSyncMsg::serialize(BinaryWriter &w) const
    {
        if (entities.size() > MAX_ENTITIES_PER_SYNC)
            throw ProtocolError("Too many entities in WorldSyncMsg");
        if (chunkCount == 0 || chunkIndex >= chunkCount)
            throw ProtocolError("WorldSyncMsg chunk out of range");

        w.writeU32(serverTick);
        w.writeU8(chunkIndex);
        w.writeU8(chunkCount);
        w.writeU16(static_cast<uint16_t>(entities.size()));
        for (const EntitySpawnMsg &entity : entities)
            entity.serialize(w);
    }

    WorldSyncMsg WorldSyncMsg::deserialize(BinaryReader &r)
    {
        WorldSyncMsg msg;
        msg.serverTick = r.readU32();
        msg.chunkIndex = r.readU8();
        msg.chunkCount = r.readU8();
        uint16_t count = r.readU16();

        if (msg.chunkCount == 0 || msg.chunkIndex >= msg.chunkCount)
            throw ProtocolError("WorldSyncMsg chunk out of range");
        if (count > MAX_ENTITIES_PER_SYNC)
            throw ProtocolError("Too many entities in WorldSyncMsg");
        if (static_cast<std::size_t>(count) * ENTITY_SPAWN_SIZE > r.remaining())
            throw ProtocolError("WorldSyncMsg count does not match payload size");

        msg.entities.reserve(count);
        for (uint16_t i = 0; i < count; ++i)
            msg.entities.push_back(EntitySpawnMsg::deserialize(r));
        return msg;
    }

    void RegisterMsg::serialize(BinaryWriter &w) const
    {
        writeCredentials(w, username, password);
    }

    RegisterMsg RegisterMsg::deserialize(BinaryReader &r)
    {
        RegisterMsg msg;
        readCredentials(r, msg.username, msg.password);
        return msg;
    }

    void AuthResultMsg::serialize(BinaryWriter &w) const
    {
        w.writeU8(static_cast<uint8_t>(result));
        w.writeU64(token);
        w.writeU8(admin ? 1 : 0);
    }

    AuthResultMsg AuthResultMsg::deserialize(BinaryReader &r)
    {
        AuthResultMsg msg;

        uint8_t rawResult = r.readU8();
        if (rawResult >= static_cast<uint8_t>(AuthResult::Count))
            throw ProtocolError("Invalid result in AuthResultMsg");
        msg.result = static_cast<AuthResult>(rawResult);

        uint64_t token = r.readU64();
        if (msg.result == AuthResult::Ok && token == 0)
            throw ProtocolError("Missing token in AuthResultMsg");
        msg.token = token;

        uint8_t rawAdmin = r.readU8();
        if (rawAdmin > 1)
            throw ProtocolError("Invalid admin flag in AuthResultMsg");
        msg.admin = rawAdmin == 1;

        return msg;
    }

    void LoginMsg::serialize(BinaryWriter &w) const
    {
        writeCredentials(w, username, password);
    }

    LoginMsg LoginMsg::deserialize(BinaryReader &r)
    {
        LoginMsg msg;
        readCredentials(r, msg.username, msg.password);
        return msg;
    }

    void ChatSendMsg::serialize(BinaryWriter &w) const
    {
        checkChatText(text);
        w.writeString(text);
    }

    ChatSendMsg ChatSendMsg::deserialize(BinaryReader &r)
    {
        ChatSendMsg msg;
        msg.text = r.readString(MAX_CHAT_LENGTH);
        checkChatText(msg.text);
        return msg;
    }

    void CheatSendMsg::serialize(BinaryWriter &w) const
    {
        checkChatText(text);
        w.writeString(text);
    }

    CheatSendMsg CheatSendMsg::deserialize(BinaryReader &r)
    {
        CheatSendMsg msg;
        msg.text = r.readString(MAX_CHAT_LENGTH);
        checkChatText(msg.text);
        return msg;
    }

    void ChatMessageMsg::serialize(BinaryWriter &w) const
    {
        if (!isValidChatUsername(username))
            throw ProtocolError("Invalid username in ChatMessageMsg");
        checkChatText(text);
        w.writeString(username);
        w.writeString(text);
    }

    ChatMessageMsg ChatMessageMsg::deserialize(BinaryReader &r)
    {
        ChatMessageMsg msg;
        msg.username = r.readString(MAX_USERNAME_LENGTH);
        if (!isValidChatUsername(msg.username))
            throw ProtocolError("Invalid username in ChatMessageMsg");
        msg.text = r.readString(MAX_CHAT_LENGTH);
        checkChatText(msg.text);
        return msg;
    }

    void ScoreboardMsg::serialize(BinaryWriter &w) const
    {
        if (entries.size() > MAX_SCOREBOARD_ENTRIES)
            throw ProtocolError("Too many entries in ScoreboardMsg");
        for (const ScoreEntry &entry : entries) {
            if (!isValidUsername(entry.first))
                throw ProtocolError("Invalid username in ScoreboardMsg");
        }

        w.writeU8(static_cast<uint8_t>(entries.size()));
        for (const ScoreEntry &entry : entries) {
            w.writeString(entry.first);
            w.writeU32(entry.second);
        }
    }

    ScoreboardMsg ScoreboardMsg::deserialize(BinaryReader &r)
    {
        ScoreboardMsg msg;
        uint8_t count = r.readU8();

        if (count > MAX_SCOREBOARD_ENTRIES)
            throw ProtocolError("Too many entries in ScoreboardMsg");

        msg.entries.reserve(count);
        for (uint8_t i = 0; i < count; ++i) {
            ScoreEntry entry;
            entry.first = r.readString(MAX_USERNAME_LENGTH);
            if (!isValidUsername(entry.first))
                throw ProtocolError("Invalid username in ScoreboardMsg");
            entry.second = r.readU32();
            msg.entries.push_back(std::move(entry));
        }
        return msg;
    }

    void SettingsRequestMsg::serialize(BinaryWriter &w) const
    {
        w.writeU64(token);
    }

    SettingsRequestMsg SettingsRequestMsg::deserialize(BinaryReader &r)
    {
        SettingsRequestMsg msg;
        msg.token = r.readU64();
        return msg;
    }

    void SettingsSaveMsg::serialize(BinaryWriter &w) const
    {
        w.writeU64(token);
        writeSettings(w, settings);
    }

    SettingsSaveMsg SettingsSaveMsg::deserialize(BinaryReader &r)
    {
        SettingsSaveMsg msg;
        msg.token = r.readU64();
        msg.settings = readSettings(r);
        return msg;
    }

    void SettingsMsg::serialize(BinaryWriter &w) const
    {
        w.writeU8(settings ? 1 : 0);
        if (settings)
            writeSettings(w, *settings);
    }

    SettingsMsg SettingsMsg::deserialize(BinaryReader &r)
    {
        SettingsMsg msg;

        uint8_t rawHasSettings = r.readU8();
        if (rawHasSettings > 1)
            throw ProtocolError("Invalid hasSettings flag in SettingsMsg");
        if (rawHasSettings == 1)
            msg.settings = readSettings(r);
        return msg;
    }

    void VoiceSendMsg::serialize(BinaryWriter &w) const
    {
        writeVoice(w, data);
    }

    VoiceSendMsg VoiceSendMsg::deserialize(BinaryReader &r)
    {
        VoiceSendMsg msg;
        msg.data = readVoice(r);
        return msg;
    }

    void VoiceFrameMsg::serialize(BinaryWriter &w) const
    {
        if (playerId >= MAX_PLAYERS)
            throw ProtocolError("Invalid playerId in VoiceFrameMsg");
        w.writeU8(playerId);
        writeVoice(w, data);
    }

    VoiceFrameMsg VoiceFrameMsg::deserialize(BinaryReader &r)
    {
        VoiceFrameMsg msg;
        msg.playerId = r.readU8();
        if (msg.playerId >= MAX_PLAYERS)
            throw ProtocolError("Invalid playerId in VoiceFrameMsg");
        msg.data = readVoice(r);
        return msg;
    }
}
