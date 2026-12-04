/*
** R-Type
** File description:
** InterpolationSystem
*/

#include "InterpolationSystem.hpp"
#include "NetSnapshots.hpp"
#include "Transform2D.hpp"
#include <algorithm>
#include <cstddef>

namespace rtype::client {

    InterpolationSystem::InterpolationSystem(InterpolationClock &clock) : _clock(clock)
    {
    }

    void InterpolationSystem::update(Registry &registry, Clock::Duration dt)
    {
        _clock.advance(dt.count());
        const double tick = _clock.renderTick();

        registry.each<NetSnapshots, Transform2D>([&](EntityHandle, NetSnapshots &net, Transform2D &transform) {
            const auto &snapshots = net.snapshots;

            if (snapshots.empty())
                return;
            if (tick <= snapshots.front().tick) {
                transform.x = snapshots.front().x;
                transform.y = snapshots.front().y;
                return;
            }
            if (tick >= snapshots.back().tick) {
                const NetSnapshots::Snapshot &b = snapshots.back();

                transform.x = b.x;
                transform.y = b.y;
                if (snapshots.size() >= 2) {
                    const NetSnapshots::Snapshot &a = snapshots[snapshots.size() - 2];
                    const double gap = static_cast<double>(b.tick - a.tick);
                    const double vx = (b.x - a.x) / gap;
                    const double vy = (b.y - a.y) / gap;
                    const double overshoot = std::min(tick - static_cast<double>(b.tick), MAX_EXTRAPOLATION_TICKS);

                    transform.x = static_cast<float>(b.x + vx * overshoot);
                    transform.y = static_cast<float>(b.y + vy * overshoot);
                }
                return;
            }
            std::size_t next = 1;

            while (snapshots[next].tick < tick)
                ++next;
            const NetSnapshots::Snapshot &a = snapshots[next - 1];
            const NetSnapshots::Snapshot &b = snapshots[next];
            const float f = static_cast<float>((tick - a.tick) / (b.tick - a.tick));

            transform.x = a.x + (b.x - a.x) * f;
            transform.y = a.y + (b.y - a.y) * f;
        });
    }
}
