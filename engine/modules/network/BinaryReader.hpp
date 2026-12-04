/*
** BinaryReader
** File description:
** BinaryReader
*/

#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace net {

    /**
     * @brief Sequential reader over a raw byte buffer, decoding
     * little-endian values.
     *
     * The reader does not own the buffer and only moves forward. Every
     * operation that would read past the end of the buffer throws
     * ProtocolError.
     */
    class BinaryReader {
        public:
            /**
             * @brief Wraps a raw buffer for reading.
             *
             * @param data Pointer to the buffer to read from; not owned,
             * must stay valid while the reader is used.
             * @param size Size of the buffer in bytes.
             */
            BinaryReader(const uint8_t *data, std::size_t size);

            /**
             * @brief Reads one byte and advances.
             *
             * @return The byte read.
             * @throw ProtocolError if the buffer is exhausted.
             */
            uint8_t readU8();

            /**
             * @brief Reads a 16-bit unsigned integer (little-endian) and
             * advances.
             *
             * @return The value read.
             * @throw ProtocolError if fewer than 2 bytes remain.
             */
            uint16_t readU16();

            /**
             * @brief Reads a 32-bit unsigned integer (little-endian) and
             * advances.
             *
             * @return The value read.
             * @throw ProtocolError if fewer than 4 bytes remain.
             */
            uint32_t readU32();

            /**
             * @brief Reads a 64-bit unsigned integer (little-endian) and
             * advances.
             *
             * @return The value read.
             * @throw ProtocolError if fewer than 8 bytes remain.
             */
            uint64_t readU64();
            
            /**
             * @brief Reads a 32-bit float (IEEE 754, little-endian bit
             * pattern) and advances.
             *
             * @return The value read.
             * @throw ProtocolError if fewer than 4 bytes remain or the
             * decoded value is NaN or infinite.
             */
            float readFloat();

            /**
             * @brief Reads a block of raw bytes and advances.
             *
             * @param count Number of bytes to read.
             * @return The bytes read, in buffer order.
             * @throw ProtocolError if fewer than @p count bytes remain.
             */
            std::vector<uint8_t> readBytes(std::size_t count);

            /**
             * @brief Reads a string prefixed by its length as a 8-bit
             * unsigned integer and advances.
             *
             * @param maxLength Maximum allowed length of the string.
             * @return The string read.
             * @throw ProtocolError if fewer than 2 bytes remain, the
             * length prefix exceeds @p maxLength, or fewer than the
             * indicated number of bytes remain.
             */
            std::string readString(std::size_t maxLength);
            
            /**
             * @brief Returns the number of bytes not yet consumed.
             *
             * @return Remaining byte count.
             */
            std::size_t remaining() const;

            /**
             * @brief Checks that the whole buffer has been consumed.
             *
             * Used to reject messages carrying trailing garbage.
             *
             * @throw ProtocolError if bytes remain unread.
             */
            void expectEnd() const;

        private:
            void need(std::size_t count) const;

            const uint8_t *_data;   ///< Wrapped buffer; not owned.
            std::size_t _size;     ///< Total size of the buffer in bytes.
            std::size_t _pos = 0;  ///< Current read position in the buffer.
    };
}
