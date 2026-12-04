/*
** R-Type
** File description:
** InterpolationClock
*/

#pragma once

#include "../../../shared/protocol/Messages.hpp"
#include <cstdint>

namespace rtype::client {

    /**
     * @brief Server time at which the entities are displayed, slightly in the
     * past so that there are two snapshots to interpolate between.
     */
    class InterpolationClock {
        public:
            static constexpr double DELAY_TICKS = 2.0 * protocol::SNAPSHOT_INTERVAL_TICKS; ///< Display delay behind the latest tick (67 ms at 30 snapshots per second).
            static constexpr double SNAP_TICKS = 5.0 * protocol::SNAPSHOT_INTERVAL_TICKS;  ///< Beyond this gap, the clock jumps to its target at once.
            static constexpr double TICKS_PER_SECOND = 60.0;   ///< Ticks of the server per second.
            static constexpr double CORRECTION = 0.03;   ///< Part of the gap caught up each frame (the target moves by jumps: too strong, the display shakes).

            /// @brief Takes the tick of a received EntityUpdate; the latest one is kept.
            /// @param tick Server tick of the snapshot.
            void onServerTick(uint32_t tick);
            /// @brief Advances the display time by one frame, pulled toward latestTick() - DELAY_TICKS.
            /// @param dtSeconds Duration of the frame.
            void advance(float dtSeconds);
            /// @brief Stops the clock until the next onServerTick() (a new room).
            void reset();

            /// @brief Server time displayed, in ticks (with a fraction).
            /// @return The display tick.
            double renderTick() const { return _renderTick; }
            /// @brief Latest server tick received.
            /// @return The tick.
            uint32_t latestTick() const { return _latestTick; }
            /// @brief Tells whether a snapshot was received since the last reset().
            /// @return true once started.
            bool started() const { return _started; }

        private:
            bool _started = false;
            uint32_t _latestTick = 0;
            double _renderTick = 0.0;
    };
}
