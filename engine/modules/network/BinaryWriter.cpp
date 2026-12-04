/*
** BinaryWriter
** File description:
** BinaryWriter
*/

#include "BinaryWriter.hpp"
#include "NetError.hpp"

namespace net {

    void BinaryWriter::writeU8(uint8_t value)
    {
        _buffer.push_back(value);
    }

    void BinaryWriter::writeU16(uint16_t value)
    {
        for (int i = 0; i < 2; i++) {
            uint8_t octet = (value >> (i * 8)) & 0xFF;
            _buffer.push_back(octet);
        }
    }

    void BinaryWriter::writeU32(uint32_t value)
    {
        for (int i = 0; i < 4; i++) {
            uint8_t octet = (value >> (i * 8)) & 0xFF;
            _buffer.push_back(octet);
        }
    }

    void BinaryWriter::writeU64(uint64_t value)
    {
        for (int i = 0; i < 8; i++) {
            uint8_t octet = (value >> (i * 8)) & 0xFF;
            _buffer.push_back(octet);
        }
    }

    void BinaryWriter::writeFloat(float value)
    {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        writeU32(bits);
    }

    void BinaryWriter::writeBytes(const std::vector<uint8_t> &bytes)
    {
        _buffer.insert(_buffer.end(), bytes.begin(), bytes.end());
    }

    void BinaryWriter::writeString(const std::string &str)
    {
        if (str.size() > UINT8_MAX) {
            throw ProtocolError("String length exceeds maximum allowed size");
        }
        writeU8(static_cast<uint8_t>(str.size()));
        writeBytes(std::vector<uint8_t>(str.begin(), str.end()));
    }

    const std::vector<uint8_t> &BinaryWriter::getData() const
    {
        return _buffer;
    }

    std::size_t BinaryWriter::getSize() const
    {
        return _buffer.size();
    }
}
