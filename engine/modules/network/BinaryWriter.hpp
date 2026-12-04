/*
** BinaryWriter
** File description:
** BinaryWriter
*/

#pragma once

#include <cstdint>
#include <vector>
#include <string>
#include <cstring>

namespace net {

    /**
     * @brief Sequential writer building a byte buffer, encoding values
     * in little-endian order.
     *
     * The payload of every protocol message is built with this class,
     * then embedded in a packet by buildPacket().
     */
    class BinaryWriter {
        public:
            /**
             * @brief Appends one byte.
             *
             * @param value Byte to append.
             */
            void writeU8(uint8_t value);

            /**
             * @brief Appends a 16-bit unsigned integer in little-endian
             * order.
             *
             * @param value Value to append.
             */
            void writeU16(uint16_t value);

            /**
             * @brief Appends a 32-bit unsigned integer in little-endian
             * order.
             *
             * @param value Value to append.
             */
            void writeU32(uint32_t value);

            /**
             * @brief Appends a 64-bit unsigned integer in little-endian
             * order.
             *
             * @param value Value to append.
             */
            void writeU64(uint64_t value);

            /**
             * @brief Appends a 32-bit float (IEEE 754, little-endian bit
             * pattern).
             *
             * @param value Value to append.
             */
            void writeFloat(float value);

            /**
             * @brief Appends a block of raw bytes without reordering.
             *
             * @param bytes Bytes to append, in order.
             */
            void writeBytes(const std::vector<uint8_t> &bytes);

            /**
             * @brief Appends a string, prefixed by its length as a 8-bit
             * unsigned integer.
             *
             * @param str String to append.
             */
            void writeString(const std::string &str);

            /**
             * @brief Returns the buffer built so far.
             *
             * @return Const reference to the internal buffer.
             */
            const std::vector<uint8_t> &getData() const;

            /**
             * @brief Returns the number of bytes written so far.
             *
             * @return Current buffer size in bytes.
             */
            std::size_t getSize() const;

        private:
            std::vector<uint8_t> _buffer;
    };
}
