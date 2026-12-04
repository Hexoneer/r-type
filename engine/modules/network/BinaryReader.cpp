/*
** BinaryReader
** File description:
** BinaryReader
*/

#include "BinaryReader.hpp"
#include "NetError.hpp"

namespace net {

    BinaryReader::BinaryReader(const uint8_t *data, std::size_t size) : _data(data), _size(size) {}

    void BinaryReader::need(std::size_t count) const
    {
        if (count > remaining())
            throw ProtocolError("Not enough data to read");
    }

    std::size_t BinaryReader::remaining() const
    {
        return _size - _pos;
    }

    uint8_t BinaryReader::readU8()
    {
        need(1);
        return _data[_pos++];
    }

    uint16_t BinaryReader::readU16()
    {
        need(2);
        uint16_t value = 0;
        for (int i = 0; i < 2; i++)
            value |= static_cast<uint16_t>(_data[_pos + i]) << (i * 8);
        _pos += 2;
        return value;
    }

    uint32_t BinaryReader::readU32()
    {
        need(4);
        uint32_t value = 0;
        for (int i = 0; i < 4; i++)
            value |= static_cast<uint32_t>(_data[_pos + i]) << (i * 8);
        _pos += 4;
        return value;
    }

    uint64_t BinaryReader::readU64()
    {
        need(8);
        uint64_t value = 0;
        for (int i = 0; i < 8; i++)
            value |= static_cast<uint64_t>(_data[_pos + i]) << (i * 8);
        _pos += 8;
        return value;
    }

    float BinaryReader::readFloat()
    {
        uint32_t bits = readU32();
        float value = 0;
        std::memcpy(&value, &bits, sizeof(value));
        if (!std::isfinite(value))
            throw ProtocolError("Invalid float (NaN or infinity)");
        return value;
    }

    std::vector<uint8_t> BinaryReader::readBytes(std::size_t count)
    {
        need(count);
        std::vector<uint8_t> bytes(count);
        std::memcpy(bytes.data(), _data + _pos, count);
        _pos += count;
        return bytes;
    }

    std::string BinaryReader::readString(std::size_t maxLength)
    {
        uint8_t length = readU8();
        if (length > maxLength)
            throw ProtocolError("String length exceeds maximum allowed size");
        std::vector<uint8_t> bytes = readBytes(length);
        return std::string(bytes.begin(), bytes.end());
    }

    void BinaryReader::expectEnd() const
    {
        if (_pos != _size)
            throw ProtocolError("Unexpected data at the end of the message");
    }
}
