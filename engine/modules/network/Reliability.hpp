/*
** Reliability
** File description:
** Reliability
*/

#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <unordered_set>
#include <vector>

namespace net {

    /**
     * @brief Compares two sequence numbers, wrapping around at 2^32.
     *
     * @param a A sequence number.
     * @param b Another one.
     * @return true if @p a was sent after @p b.
     */
    bool isNewerSequence(uint32_t a, uint32_t b);

    /**
     * @brief Drops the duplicated packets of a session and, for the messages whose newer copy
     * replaces the older one (positions, inputs), the ones that arrive late.
     *
     * UDP may deliver a datagram twice or out of order.
     */
    class SequenceFilter {
        public:
            /**
             * @brief Tells whether a received packet is handled.
             *
             * The first packet is always accepted; then a packet with the same sequence as the
             * last one is a duplicate, a newer one is accepted and becomes the last one.
             *
             * @param sequence Sequence of the packet.
             * @param keepOlder What to do with a packet older than the last one: true to accept it
             * (an event, a chat line), false to drop it (a state replaced by the next one).
             * @return true if the packet is handled.
             */
            bool accept(uint32_t sequence, bool keepOlder);

            /// @brief Starts a session from a known packet (the answer that opened it).
            /// @param sequence Sequence of that packet.
            void start(uint32_t sequence);

            /// @brief Forgets the session: the next packet is accepted whatever its sequence.
            void reset();

            /// @brief Sequence of the newest packet accepted.
            /// @return The sequence, 0 before the first one.
            uint32_t last() const { return _last; }

        private:
            bool _started = false;
            uint32_t _last = 0;
    };

    /**
     * @brief The reliable packets sent and not acknowledged yet, sent again until their Ack.
     *
     * The same bytes are sent again, with the same sequence: the receiver knows it is a resend.
     */
    class ReliableSender {
        public:
            using Clock = std::chrono::steady_clock;   ///< Clock of the resends.

            /// @brief Keeps a reliable packet until its acknowledgment.
            /// @param sequence Sequence of the packet.
            /// @param bytes The whole datagram, sent again as is.
            /// @param now When it was sent.
            void track(uint32_t sequence, std::vector<uint8_t> bytes, Clock::time_point now);

            /// @brief The peer acknowledged a packet: it is no longer sent again.
            /// @param sequence Sequence of the acknowledged packet.
            void acknowledge(uint32_t sequence) { _pending.erase(sequence); }

            /// @brief Forgets every packet (the session ended).
            void clear() { _pending.clear(); }

            /// @brief Packets waiting for their acknowledgment.
            /// @return The count.
            std::size_t pending() const { return _pending.size(); }

            /**
             * @brief Sends again the packets not acknowledged for @p delay.
             *
             * @param now Current time.
             * @param delay Time without acknowledgment before a packet is sent again.
             * @param maxRetries Resends of a packet before giving up.
             * @param send Called with the bytes of each packet to send again.
             * @return false if a packet was resent @p maxRetries times without answer: the peer is
             * lost (nothing more is sent).
             */
            template <typename Send>
            bool resendDue(Clock::time_point now, Clock::duration delay, int maxRetries, Send &&send)
            {
                for (auto &[sequence, packet] : _pending) {
                    if (now - packet.lastSent < delay)
                        continue;
                    if (packet.retries >= maxRetries)
                        return false;
                    send(packet.bytes);
                    packet.lastSent = now;
                    packet.retries++;
                }
                return true;
            }

        private:
            class Pending {
            public:
                std::vector<uint8_t> bytes;
                Clock::time_point lastSent;
                int retries = 0;
            };

            std::map<uint32_t, Pending> _pending;
    };

    /**
     * @brief The reliable packets already handled: a resend whose Ack was lost must be
     * acknowledged again, but not handled twice.
     */
    class ReliableReceiver {
        public:
            /// @brief Records a reliable packet.
            /// @param sequence Sequence of the packet.
            /// @return true the first time, false for a resend already handled.
            bool firstTime(uint32_t sequence) { return _handled.insert(sequence).second; }

            /**
             * @brief Forgets the packets much older than @p latest, so that the set stays small.
             *
             * @param latest Sequence of the newest packet received.
             * @param window Packets kept behind it.
             */
            void prune(uint32_t latest, uint32_t window = 1000);

            /// @brief Forgets every packet (a new session).
            void clear() { _handled.clear(); }

        private:
            std::unordered_set<uint32_t> _handled;
    };
}
