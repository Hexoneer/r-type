/*
** PacketFormat
** File description:
** PacketFormat
*/

#include "PacketFormat.hpp"
#include "BinaryReader.hpp"
#include "BinaryWriter.hpp"
#include "NetError.hpp"

namespace net {

    std::vector<uint8_t> PacketFormat::build(uint8_t type, uint32_t sequence, const std::vector<uint8_t> &payload) const
    {
        BinaryWriter packet;

        if (payload.size() > maxPayloadSize())
            throw ProtocolError("Payload too large");
        packet.writeU16(magic);
        packet.writeU8(version);
        packet.writeU8(type);
        packet.writeU32(sequence);
        packet.writeU16(static_cast<uint16_t>(payload.size()));
        for (uint8_t byte : payload)
            packet.writeU8(byte);
        return packet.getData();
    }

    std::optional<RawPacket> PacketFormat::parse(const uint8_t *data, std::size_t size) const noexcept
    {
        if (data == nullptr || size < HEADER_SIZE || size > maxPacketSize)
            return std::nullopt;

        try {
            BinaryReader reader(data, size);
            RawPacket packet;

            packet.header.magic = reader.readU16();
            if (packet.header.magic != magic)
                return std::nullopt;
            packet.header.version = reader.readU8();
            if (packet.header.version != version)
                return std::nullopt;
            packet.header.type = reader.readU8();
            if (isValidType && !isValidType(packet.header.type))
                return std::nullopt;
            packet.header.sequence = reader.readU32();
            packet.header.payloadSize = reader.readU16();
            if (packet.header.payloadSize != reader.remaining())
                return std::nullopt;
            if (packet.header.payloadSize != 0 && hasNoPayload && hasNoPayload(packet.header.type))
                return std::nullopt;
            packet.payload = reader.readBytes(packet.header.payloadSize);
            return packet;
        } catch (...) {
            return std::nullopt;
        }
    }
}
