/*
** Packet
** File description:
** Packet
*/

#pragma once

#include "OpCode.hpp"
#include "PacketFormat.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace rtype::protocol {

    constexpr uint16_t PROTOCOL_MAGIC = 0x5254;       ///< Magic number ("RT") identifying an R-Type datagram.
    constexpr uint8_t PROTOCOL_VERSION = 17;          ///< Current protocol version; packets with another version are rejected.
    constexpr std::size_t HEADER_SIZE = net::HEADER_SIZE; ///< Size in bytes of the serialized PacketHeader.
    constexpr std::size_t MAX_PACKET_SIZE = 1200;     ///< Upper bound on a whole datagram (kept below common MTU limits).
    constexpr std::size_t MAX_PAYLOAD_SIZE = MAX_PACKET_SIZE - HEADER_SIZE; ///< Upper bound on the payload of one packet.

    /**
     * @brief Fixed-size header of every protocol packet, serialized
     * little-endian by buildPacket(): magic (U16), version (U8), opcode
     * (U8), sequence (U32), payloadSize (U16).
     */
    class PacketHeader {
    public:
        uint16_t magic = PROTOCOL_MAGIC;          ///< Must match PROTOCOL_MAGIC.
        uint8_t version = PROTOCOL_VERSION;       ///< Must match PROTOCOL_VERSION.
        OpCode opcode = OpCode::Heartbeat;        ///< Type of the message; validated by isValidOpCode().
        uint32_t sequence = 0;                    ///< Sequence number of the packet.
        uint16_t payloadSize = 0;                 ///< Payload size in bytes; must match the actual payload size.
    };

    /**
     * @brief A parsed protocol packet: (validated header, raw payload bytes
     * to be decoded per the opcode).
     */
    using Packet = std::pair<PacketHeader, std::vector<uint8_t>>;

    /**
     * @brief Serializes a message into a ready-to-send datagram:
     * header followed by the payload, all little-endian.
     *
     * @param opcode Type of the message.
     * @param sequence Sequence number of the message.
     * @param payload Payload bytes, whose content depends on @p opcode.
     * @return The serialized packet bytes.
     * @throw ProtocolError if @p payload exceeds MAX_PAYLOAD_SIZE.
     */
    std::vector<uint8_t> buildPacket(OpCode opcode, uint32_t sequence, const std::vector<uint8_t> &payload);

    /**
     * @brief Parses and validates a received datagram.
     *
     * Checks the size bounds, the magic number, the version, the opcode
     * and the consistency between payloadSize and the actual remaining
     * bytes. Never throws: any violation yields an empty optional, so
     * malformed datagrams can simply be dropped.
     *
     * @param data Pointer to the datagram bytes.
     * @param size Size of the datagram in bytes.
     * @return The parsed Packet, or std::nullopt if the datagram is
     * malformed.
     */
    std::optional<Packet> parsePacket(const uint8_t *data, std::size_t size) noexcept;

    /**
     * @brief Format of the R-Type packets, given to the network module of the engine
     * (magic, version, the opcodes and the ones without payload).
     *
     * @return The format, built once.
     */
    const net::PacketFormat &packetFormat();
}
