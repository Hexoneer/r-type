/*
** R-Type
** File description:
** NetSnapshots
*/

#include "NetSnapshots.hpp"

namespace rtype::client {

    void NetSnapshots::push(uint32_t tick, float x, float y)
    {
        if (!snapshots.empty() && tick <= snapshots.back().tick)
            return;
        snapshots.push_back(Snapshot{tick, x, y});
        if (snapshots.size() > MAX)
            snapshots.pop_front();
    }
}
