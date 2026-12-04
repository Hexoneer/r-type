/*
** NetError
** File description:
** NetError
*/

#pragma once

#include <stdexcept>

namespace net {

    /**
     * @brief Thrown on a malformed or oversized message: truncated buffer, invalid float,
     * trailing bytes, payload too large.
     *
     * The receiving side catches it and drops the datagram: a bad packet never stops a peer.
     */
    class ProtocolError : public std::runtime_error {
        public:
            using std::runtime_error::runtime_error;
    };
}
