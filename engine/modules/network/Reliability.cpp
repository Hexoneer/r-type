/*
** Reliability
** File description:
** Reliability
*/

#include "Reliability.hpp"
#include <utility>

namespace net {

    bool isNewerSequence(uint32_t a, uint32_t b)
    {
        return static_cast<int32_t>(a - b) > 0;
    }

    bool SequenceFilter::accept(uint32_t sequence, bool keepOlder)
    {
        if (!_started) {
            start(sequence);
            return true;
        }
        if (sequence == _last)
            return false;
        if (isNewerSequence(sequence, _last)) {
            _last = sequence;
            return true;
        }
        return keepOlder;
    }

    void SequenceFilter::start(uint32_t sequence)
    {
        _started = true;
        _last = sequence;
    }

    void SequenceFilter::reset()
    {
        _started = false;
        _last = 0;
    }

    void ReliableSender::track(uint32_t sequence, std::vector<uint8_t> bytes, Clock::time_point now)
    {
        _pending[sequence] = Pending{std::move(bytes), now, 0};
    }

    void ReliableReceiver::prune(uint32_t latest, uint32_t window)
    {
        const uint32_t oldest = latest - window;

        for (auto it = _handled.begin(); it != _handled.end();) {
            if (isNewerSequence(oldest, *it))
                it = _handled.erase(it);
            else
                ++it;
        }
    }
}
