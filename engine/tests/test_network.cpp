/*
** R-Type
** File description:
** test_network
*/

#include "PacketFormat.hpp"
#include "Reliability.hpp"
#include "NetError.hpp"
#include "TestUtils.hpp"
#include <vector>

// Network module of the engine, without any socket: packet format, sequences, reliability.

static void testPacketFormat()
{
    net::PacketFormat format{0xABCD, 3, 64, [](uint8_t type) { return type == 1 || type == 2; },
        [](uint8_t type) { return type == 2; }};
    const std::vector<uint8_t> payload{9, 8, 7};
    std::vector<uint8_t> bytes = format.build(1, 42, payload);

    CHECK(bytes.size() == net::HEADER_SIZE + payload.size());
    std::optional<net::RawPacket> packet = format.parse(bytes.data(), bytes.size());
    CHECK(packet.has_value());
    CHECK(packet->header.type == 1);
    CHECK(packet->header.sequence == 42);
    CHECK(packet->payload == payload);

    // Truncated, unknown type, payload on a type without one, other magic or version: dropped.
    CHECK(!format.parse(bytes.data(), bytes.size() - 1));
    CHECK(!format.parse(format.build(3, 0, {}).data(), net::HEADER_SIZE));
    std::vector<uint8_t> withPayload = format.build(2, 0, {1});
    CHECK(!format.parse(withPayload.data(), withPayload.size()));
    net::PacketFormat other = format;
    other.version = 4;
    CHECK(!other.parse(bytes.data(), bytes.size()));
    other = format;
    other.magic = 0x1234;
    CHECK(!other.parse(bytes.data(), bytes.size()));
    CHECK(!format.parse(nullptr, 0));

    // Payload too large for the packet size.
    bool thrown = false;
    try {
        format.build(1, 0, std::vector<uint8_t>(format.maxPayloadSize() + 1));
    } catch (const net::ProtocolError &) {
        thrown = true;
    }
    CHECK(thrown);
}

static void testSequences()
{
    CHECK(net::isNewerSequence(2, 1));
    CHECK(!net::isNewerSequence(1, 2));
    CHECK(net::isNewerSequence(0, 0xFFFFFFFF));   // wraps around

    net::SequenceFilter filter;
    CHECK(filter.accept(10, false));    // first packet
    CHECK(!filter.accept(10, true));    // duplicate
    CHECK(filter.accept(12, false));    // newer
    CHECK(!filter.accept(11, false));   // late state: dropped
    CHECK(filter.accept(11, true));     // late event: kept
    CHECK(filter.last() == 12);
    filter.reset();
    CHECK(filter.accept(3, false));     // new session
    filter.start(100);
    CHECK(!filter.accept(100, true));
}

static void testReliableSender()
{
    using Clock = net::ReliableSender::Clock;
    const Clock::time_point start = Clock::now();
    const auto delay = std::chrono::milliseconds(200);
    net::ReliableSender sender;
    int sent = 0;
    auto send = [&sent](const std::vector<uint8_t> &) { ++sent; };

    sender.track(1, {1}, start);
    sender.track(2, {2}, start);
    CHECK(sender.pending() == 2);
    CHECK(sender.resendDue(start + std::chrono::milliseconds(100), delay, 3, send));
    CHECK(sent == 0);   // not due yet
    sender.acknowledge(1);
    CHECK(sender.resendDue(start + delay, delay, 3, send));
    CHECK(sent == 1);   // only the packet without Ack
    for (int i = 2; i <= 3; ++i)
        CHECK(sender.resendDue(start + delay * i, delay, 3, send));
    CHECK(sent == 3);
    CHECK(!sender.resendDue(start + delay * 4, delay, 3, send));   // given up
    sender.clear();
    CHECK(sender.pending() == 0);
}

static void testReliableReceiver()
{
    net::ReliableReceiver receiver;

    CHECK(receiver.firstTime(5));
    CHECK(!receiver.firstTime(5));   // resend already handled
    receiver.prune(5000, 1000);
    CHECK(receiver.firstTime(5));    // forgotten, far behind
    receiver.clear();
    CHECK(receiver.firstTime(5000));
}

int main()
{
    testPacketFormat();
    testSequences();
    testReliableSender();
    testReliableReceiver();
    return TEST_MAIN_END();
}
