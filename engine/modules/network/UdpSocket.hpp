/*
** UdpSocket
** File description:
** UdpSocket
*/

#pragma once

#include "NetworkExport.hpp"

#include <asio.hpp>
#include <array>
#include <cstdint>
#include <functional>
#include <vector>
#include <atomic>

namespace net {
    /**
     * @brief UDP socket on Asio, shared by the client and the server (built as the shared library
     * shared_network), counting the packets and bytes for the network stats.
     */
    class ENGINE_NETWORK_API UdpSocket {
        public:
            using Endpoint = asio::ip::udp::endpoint;   ///< Address of a peer (IP and port).

            /// Called for each datagram received, from the thread running the io_context.
            using ReceiveHandler = std::function<void(const uint8_t *data, std::size_t size, const Endpoint &from)>;
            /// @brief Opens the socket.
            /// @param ctx Asio context running the receives.
            /// @param port Port to bind (0: any free port, for a client).
            UdpSocket(asio::io_context &ctx, uint16_t port);

            UdpSocket(const UdpSocket &) = delete;
            UdpSocket& operator=(const UdpSocket &) = delete;

            /// @brief Starts receiving: @p handler is called for every datagram, until close() or cancel().
            /// @param handler Function called with each datagram.
            void startReceive(ReceiveHandler handler);
            /// @brief Sends one datagram.
            /// @param data Bytes of the datagram.
            /// @param to Address of the peer.
            void sendTo(const std::vector<uint8_t> &data, const Endpoint &to);
            /// @brief Port the socket is bound to.
            /// @return The port.
            uint16_t getLocalPort() const;
            /// @brief Closes the socket; errors are ignored.
            void close();
            /// @brief Aborts the pending receive, before a new startReceive() on the same socket.
            void cancel();
            /// @brief Datagrams sent since the opening.
            /// @return The count.
            uint64_t packetsSent() const { return _packetsSent; }
            /// @brief Bytes sent since the opening.
            /// @return The count.
            uint64_t bytesSent() const { return _bytesSent; }
            /// @brief Datagrams received since the opening.
            /// @return The count.
            uint64_t packetsReceived() const { return _packetsReceived; }
            /// @brief Bytes received since the opening.
            /// @return The count.
            uint64_t bytesReceived() const { return _bytesReceived; }

        private:
            void doReceive();
            asio::ip::udp::socket _socket;
            std::array<uint8_t, 2048> _recvBuffer{};
            Endpoint _sender;
            ReceiveHandler _handler;
            std::atomic<uint64_t> _packetsSent{0};
            std::atomic<uint64_t> _bytesSent{0};
            std::atomic<uint64_t> _packetsReceived{0};
            std::atomic<uint64_t> _bytesReceived{0};
        };
}
