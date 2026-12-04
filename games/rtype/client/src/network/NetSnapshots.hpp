/*
** R-Type
** File description:
** NetSnapshots
*/

#pragma once

#include "ecs/IComponents.hpp"
#include <cstddef>
#include <cstdint>
#include <deque>

namespace rtype::client {

    /**
     * @brief Last positions received from the server for an entity, oldest first.
     */
    class NetSnapshots : public IComponents {
        public:
            /// @brief Position of the entity at one server tick.
            class Snapshot {
                public:
                    uint32_t tick;   ///< Server tick.
                    float x;         ///< Horizontal position.
                    float y;         ///< Vertical position.
            };

            static constexpr std::size_t MAX = 16;   ///< Positions kept.

            ~NetSnapshots() override = default;

            /**
             * @brief Adds a position, dropping the oldest one above MAX.
             *
             * Ignored if @p tick is not newer than the last one: UDP can
             * deliver the packets out of order.
             *
             * @param tick Server tick of the position.
             * @param x Horizontal position.
             * @param y Vertical position.
             */
            void push(uint32_t tick, float x, float y);

            std::deque<Snapshot> snapshots;   ///< Positions, oldest first.
    };
}
