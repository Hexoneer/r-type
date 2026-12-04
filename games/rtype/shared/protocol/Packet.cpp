/*
** Packet
** File description:
** Packet
*/

#include "Packet.hpp"
#include <magic_enum/magic_enum.hpp>

namespace rtype::protocol {

    bool isValidOpCode(uint8_t raw)
    {
        auto code = magic_enum::enum_cast<OpCode>(raw);

        if (code.has_value()) {
            return true;
        } else {
            return false;
        }
    }

    bool isReliable(OpCode opcode)
    {
        switch (opcode) {
            case OpCode::EntitySpawn:
            case OpCode::EntityDestroy:
            case OpCode::PlayerLeft:
            case OpCode::ChatMessage:
            case OpCode::LevelChange:
                return true;
            default:
                return false;
        }
    }

    bool hasNoPayload(OpCode opcode)
    {
        switch (opcode) {
            case OpCode::Disconnect:
            case OpCode::Heartbeat:
            case OpCode::RoomListRequest:
            case OpCode::ScoreboardRequest:
                return true;
            default:
                return false;
        }
    }

    const net::PacketFormat &packetFormat()
    {
        static const net::PacketFormat format{PROTOCOL_MAGIC, PROTOCOL_VERSION, MAX_PACKET_SIZE, isValidOpCode,
            [](uint8_t type) { return hasNoPayload(static_cast<OpCode>(type)); }};

        return format;
    }

    std::vector<uint8_t> buildPacket(OpCode opcode, uint32_t sequence, const std::vector<uint8_t> &payload)
    {
        return packetFormat().build(static_cast<uint8_t>(opcode), sequence, payload);
    }

    std::optional<Packet> parsePacket(const uint8_t *data, std::size_t size) noexcept
    {
        std::optional<net::RawPacket> raw = packetFormat().parse(data, size);

        if (!raw)
            return std::nullopt;
        PacketHeader header{raw->header.magic, raw->header.version, static_cast<OpCode>(raw->header.type),
            raw->header.sequence, raw->header.payloadSize};

        return Packet{header, std::move(raw->payload)};
    }
}