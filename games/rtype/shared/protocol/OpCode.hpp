/*
** OpCode
** File description:
** OpCode
*/

#pragma once

#include <cstdint>

namespace rtype::protocol {

    /**
     * @brief Type of a protocol message, carried in the packet header.
     */
    enum class OpCode : uint8_t {
        Connect = 0x01,       ///< Client asks to join the game.
        ConnectAck = 0x02,    ///< Server accepts the connection.
        Disconnect = 0x03,    ///< Clean disconnection of a peer.
        Heartbeat = 0x04,     ///< Keep-alive message.
        Ack = 0x05,           ///< Acknowledgment of a packet.
        ConnectRefused = 0x06,///< Server refuses the connection.
        RoomListRequest = 0x07,///< Client asks for the open rooms (no need to be connected).
        RoomList = 0x08,      ///< Server sends the open rooms and their player count.

        Register = 0x09,      ///< Client asks to register a new account.
        Login = 0x0A,         ///< Client asks to log in with an existing account.
        AuthResult = 0x0B,    ///< Server sends the result of a registration or login attempt.

        PlayerInput = 0x10,   ///< Client sends its player's inputs.

        EntitySpawn = 0x20,  ///< Server announces a new entity.
        EntityUpdate = 0x21, ///< Server sends the state of known entities.
        EntityDestroy = 0x22,///< Server announces an entity destruction.
        WorldSync = 0x23,    ///< Server sends every living entity, so that the client fixes what it missed.

        PlayerLeft = 0x31,   ///< Server announces a player left the game.
        Kicked = 0x32,       ///< Server tells a client it was removed from its room (kick or ban).
        GameStatus = 0x33,   ///< Server sends the lives and score of the players, and the game over.
        LevelChange = 0x34,  ///< Server tells the players of a room that it goes on with another level.

        ChatSend = 0x40,     ///< Client sends a chat line to its room.
        ChatMessage = 0x41,  ///< Server broadcasts a chat line to the players of a room.
        CheatSend = 0x42,    ///< Client of an admin account sends a cheat command to its room (answered by chat lines).

        ScoreboardRequest = 0x50,///< Client asks for the best scores (no need to be connected).
        Scoreboard = 0x51,   ///< Server sends the best scores of the accounts.

        SettingsRequest = 0x60,///< Client asks for the settings stored in its account (token, no need to be seated).
        SettingsSave = 0x61, ///< Client stores its settings in its account (token, no need to be seated).
        Settings = 0x62,     ///< Server sends the settings stored in the account, if any.

        VoiceSend = 0x70, ///< Client sends 20 ms of its voice (Opus).
        VoiceFrame = 0x71, ///< Server relays the voice of a player to the others of its room.
    };

    /**
     * @brief Checks whether a raw byte is a valid OpCode value.
     *
     * @param raw Raw opcode byte read from a packet.
     * @return true if @p raw maps to a value of OpCode.
     */
    bool isValidOpCode(uint8_t raw);

    /**
     * @brief Checks whether a message type is reliable (must be acknowledged).
     *
     * @param opcode Type of the message.
     * @return true if @p opcode is reliable.
     */
    bool isReliable(OpCode opcode);

    /**
     * @brief Checks whether a message type must have an empty payload.
     *
     * @param opcode Type of the message.
     * @return true if @p opcode carries no payload.
     */
    bool hasNoPayload(OpCode opcode);
}
