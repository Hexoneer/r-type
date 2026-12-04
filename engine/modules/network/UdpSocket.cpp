/*
** UdpSocket
** File description:
** UdpSocket
*/

#include "UdpSocket.hpp"

namespace net {

    UdpSocket::UdpSocket(asio::io_context &ctx, uint16_t port) : _socket(ctx, Endpoint(asio::ip::udp::v4(), port))
    {
    }

    void UdpSocket::startReceive(ReceiveHandler handler)
    {
        _handler = std::move(handler);
        doReceive();
    }

    void UdpSocket::doReceive()
    {
        _socket.async_receive_from(
            asio::buffer(_recvBuffer),
            _sender,
            [this](const asio::error_code &ec, std::size_t bytesReceived) {
                if (ec == asio::error::operation_aborted || !_socket.is_open())
                    return;
                if (!ec && _handler) {
                    _packetsReceived++;
                    _bytesReceived += bytesReceived;
                    _handler(_recvBuffer.data(), bytesReceived, _sender);
                }
                doReceive();
            });
    }

    void UdpSocket::sendTo(const std::vector<uint8_t> &data, const Endpoint &to)
    {
        asio::error_code ec;
        _socket.send_to(asio::buffer(data), to, 0, ec);
        if (!ec) {
            _packetsSent++;
            _bytesSent += data.size();
        }
    }

    uint16_t UdpSocket::getLocalPort() const
    {
        asio::error_code ec;
        Endpoint local = _socket.local_endpoint(ec);
        if (ec)
            return 0;
        return local.port();
    }

    void UdpSocket::cancel()
    {
        asio::error_code ec;
        _socket.cancel(ec);
    }

    void UdpSocket::close()
    {
        asio::error_code ec;
        _socket.close(ec);
    }
}