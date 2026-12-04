/*
** R-Type
** File description:
** InterpolationSystem
*/

#pragma once

#include "system/ISystem.hpp"
#include "InterpolationClock.hpp"

namespace rtype::client {

    /**
     * @brief Writes in the Transform2D of each network entity its position at
     * the clock's render tick (Phase::Render, registered before the RenderSystem).
     */
    class InterpolationSystem : public ISystem {
        public:
            static constexpr double MAX_EXTRAPOLATION_TICKS = 2.0 * protocol::SNAPSHOT_INTERVAL_TICKS; ///< Survives one lost snapshot; 67 ms ahead at most at 30 Hz.

            /**
             * @param clock Clock shared with the ClientNetSystem; must outlive the system.
             */
            explicit InterpolationSystem(InterpolationClock &clock);
            ~InterpolationSystem() override = default;

            void update(Registry &registry, Clock::Duration dt) override;

        private:
            InterpolationClock &_clock;
    };
}
