/*
** R-Type
** File description:
** test_input_window
*/

// Opens a real Raylib window and checks RaylibInput against it.
// Raylib cannot fake key events, so this checks the real backend in its "no key touched" state:
// every Keyboard value is accepted without crashing and reads as up.
// Needs a display (X11/Wayland, or `xvfb-run`): without one the test is skipped (exit code 77).

#include "RaylibInput.hpp"
#include "RaylibRenderer.hpp"
#include "InputSystem.hpp"
#include "Engine.hpp"
#include "TestUtils.hpp"
#include <raylib.h>

static void testAllKeysUpOnIdleWindow(RaylibInput& input)
{
    for (int k = 0; k < static_cast<int>(Keyboard::Count); ++k) {
        Keyboard key = static_cast<Keyboard>(k);

        CHECK(!input.isKeyDown(key));
        CHECK(!input.isKeyPressed(key));
        CHECK(!input.isKeyReleased(key));
    }
    // Out-of-range values (never produced by the enum itself) must not crash either.
    CHECK(!input.isKeyDown(Keyboard::Count));
}

static void testSystemWithRealBackend(RaylibRenderer& renderer, RaylibInput& input)
{
    Engine e;
    enum class Test : ActionId { Up, Shoot, Count };
    InputSystem& sys = e.scheduler().add<InputSystem>(Phase::Input, input);

    sys.bind(Test::Up, Keyboard::Up);
    sys.bind(Test::Shoot, Keyboard::Space);

    for (int i = 0; i < 5 && renderer.isOpen(); ++i) {
        renderer.beginFrame();
        renderer.endFrame();   // Raylib polls the keyboard here
        e.step(Clock::Duration{1.0f / 60.0f});
    }
    for (int a = 0; a < static_cast<int>(Test::Count); ++a)
        CHECK(!sys.isActionDown(static_cast<Test>(a)));
}

int main()
{
    SetTraceLogLevel(LOG_ERROR);
    RaylibRenderer renderer(320, 180, "R-Type input test");

    if (!renderer.isOpen()) {
        std::puts("SKIP: no display available");
        return 77;
    }
    RaylibInput input;

    testAllKeysUpOnIdleWindow(input);
    testSystemWithRealBackend(renderer, input);
    return TEST_MAIN_END();
}
