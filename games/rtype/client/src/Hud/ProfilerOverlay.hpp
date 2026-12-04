/*
** R-Type
** File description:
** ProfilerOverlay
*/

#ifndef PROFILEROVERLAY_HPP_
#define PROFILEROVERLAY_HPP_

#include <vector>
#include "Profiler.hpp"
#include "Registry.hpp"
#include "system/ISystem.hpp"
#include "InputSystem.hpp"

/**
 * @brief F3: shows the time taken by each system of the scheduler (average and
 * worst of the last half second), slowest first.
 *
 * The profiler only runs while the overlay is shown.
 */
class ProfilerOverlay : public ISystem {
    public:
        /// @brief Builds the overlay.
        /// @param profiler Profiler of the scheduler.
        /// @param input Reads the F3 key.
        ProfilerOverlay(Profiler &profiler, const InputSystem &input) : _profiler(profiler), _input(input) {}

        /// @brief Toggles on F3 and refreshes the table.
        /// @param registry ECS world of the client.
        /// @param dt Duration of the tick.
        void update(Registry &registry, Clock::Duration dt) override;
        /// @brief Tells whether the overlay is shown: the debug view goes with it (HitboxOverlay).
        /// @return true while shown.
        bool visible() const { return _visible; }

    private:
        void show(Registry &registry, double elapsed);
        void hide(Registry &registry);
        void addText(Registry &registry, const std::string &content, float y, uint8_t r, uint8_t g, uint8_t b);

        Profiler &_profiler;
        const InputSystem &_input;
        bool _visible = false;
        bool _firstWindow = false;   // just shown: refreshed on the next frame
        Profiler::Clock::time_point _windowStart;
        std::vector<EntityHandle> _entities;
};

#endif /* !PROFILEROVERLAY_HPP_ */
