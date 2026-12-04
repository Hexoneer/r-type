/*
** ProtocolError
** File description:
** ProtocolError
*/

#pragma once

#include "BinaryReader.hpp"
#include "BinaryWriter.hpp"
#include "NetError.hpp"

/**
 * @brief The R-Type protocol: its messages (Messages.hpp), opcodes (OpCode.hpp) and packet
 * format (Packet.hpp), built on the network module of the engine.
 */
namespace rtype::protocol {

    /// Thrown by the serialization on a malformed message (net::ProtocolError of the engine).
    using ProtocolError = net::ProtocolError;
    /// Reads the payload of a message (net::BinaryReader of the engine).
    using BinaryReader = net::BinaryReader;
    /// Writes the payload of a message (net::BinaryWriter of the engine).
    using BinaryWriter = net::BinaryWriter;
}
