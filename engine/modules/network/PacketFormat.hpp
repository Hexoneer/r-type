/*
** PacketFormat
** File description:
** PacketFormat
*/

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace net {

    constexpr std::size_t HEADER_SIZE = 10;   ///< Bytes of the header of every packet.

    /**
     * @brief Header of a packet, written little-endian: magic (u16), version (u8),
     * type (u8), sequence (u32), payload size (u16).
     */
    class PacketHeader {
    public:
        uint16_t magic = 0;        ///< Identifies the datagrams of the game.
        uint8_t version = 0;       ///< Version of the protocol of the game.
        uint8_t type = 0;          ///< Type of the message (an opcode of the game).
        uint32_t sequence = 0;     ///< Sequence number of the packet in its session.
        uint16_t payloadSize = 0;  ///< Bytes after the header.
    };

    /// @brief A parsed packet: its header and its payload, decoded by the game according to the type.
    class RawPacket {
    public:
        PacketHeader header;            ///< Checked header.
        std::vector<uint8_t> payload;   ///< Payload bytes.
    };

    /**
     * @brief What a game says about its packets: the engine builds and checks the header,
     * the game decides which types exist.
     *
     * @code
     * net::PacketFormat format{0x5254, 14, 1200, isValidOpCode, hasNoPayload};
     * std::vector<uint8_t> bytes = format.build(0x10, sequence, payload);
     * std::optional<net::RawPacket> packet = format.parse(data, size);
     * @endcode
     */
    class PacketFormat {
    public:
        uint16_t magic = 0;                   ///< Magic number of the game.
        uint8_t version = 0;                  ///< Packets of another version are dropped.
        std::size_t maxPacketSize = 1200;     ///< Biggest datagram, header included (kept under the MTU).
        std::function<bool(uint8_t)> isValidType;   ///< Whether a type byte is a message of the game (any if empty).
        std::function<bool(uint8_t)> hasNoPayload;  ///< Whether a type must come with an empty payload (none if empty).

        /// @brief Biggest payload of one packet.
        /// @return maxPacketSize - HEADER_SIZE.
        std::size_t maxPayloadSize() const { return maxPacketSize - HEADER_SIZE; }

        /**
         * @brief Serializes a packet: header followed by the payload.
         *
         * @param type Type of the message.
         * @param sequence Sequence number of the packet.
         * @param payload Payload bytes.
         * @return The bytes of the datagram.
         * @throws ProtocolError If the payload is bigger than maxPayloadSize().
         */
        std::vector<uint8_t> build(uint8_t type, uint32_t sequence, const std::vector<uint8_t> &payload) const;

        /**
         * @brief Parses and checks a received datagram: size bounds, magic, version, type and
         * payload size.
         *
         * Never throws: a malformed datagram gives nullopt and can simply be dropped.
         *
         * @param data Bytes of the datagram.
         * @param size Number of bytes.
         * @return The packet, or nullopt if the datagram is malformed.
         */
        std::optional<RawPacket> parse(const uint8_t *data, std::size_t size) const noexcept;
    };
}
