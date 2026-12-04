/*
** R-Type
** File description:
** test_input
*/

#include "InputSystem.hpp"
#include "Controls/Controls.hpp"
#include "KeyNames.hpp"
#include "Engine.hpp"
#include "TestUtils.hpp"
#include <set>

// The engine binds no action: R-Type binds its own (Controls/Controls.cpp), tested here.

// Headless device: the test sets which keys are held / pressed / released, no window needed.
class FakeInput : public IInput {
public:
    std::set<Keyboard> down;
    std::set<Keyboard> pressed;
    std::set<Keyboard> released;
    std::set<PadButton> buttonsDown;
    std::set<PadButton> buttonsPressed;
    int updates = 0;

    void update() override { ++updates; }
    bool isKeyDown(Keyboard k) const override { return down.count(k) > 0; }
    bool isKeyPressed(Keyboard k) const override { return pressed.count(k) > 0; }
    bool isKeyReleased(Keyboard k) const override { return released.count(k) > 0; }
    bool isGamepadConnected() const override { return true; }
    bool isButtonDown(PadButton b) const override { return buttonsDown.count(b) > 0; }
    bool isButtonPressed(PadButton b) const override { return buttonsPressed.count(b) > 0; }

    // Simulates a key going down on this frame.
    void press(Keyboard k) { down.insert(k); pressed.insert(k); }
    // Simulates a key going up on this frame.
    void release(Keyboard k) { down.erase(k); released.insert(k); }
    // Next frame: one-frame events are gone.
    void nextFrame() { pressed.clear(); released.clear(); buttonsPressed.clear(); }
    void pressButton(PadButton b) { buttonsDown.insert(b); buttonsPressed.insert(b); }
};

static const Clock::Duration kDt{1.0f / 60.0f};

static void testEnumLayout()
{
    CHECK(static_cast<int>(Keyboard::Unknown) == 0);
    CHECK(static_cast<int>(Keyboard::Count) > 100);
    CHECK(static_cast<int>(Action::Count) == 9);
}

// A fresh system knows no action: any identifier reads as not held, and binding one creates it.
static void testNoActionByDefault()
{
    FakeInput in;
    InputSystem sys(in);
    Registry r;

    in.press(Keyboard::Space);
    sys.update(r, kDt);
    CHECK(!sys.isActionDown(ActionId{0}));
    CHECK(!sys.isActionPressed(ActionId{500}));
    CHECK(sys.keys(ActionId{3}).empty());
    sys.bind(ActionId{42}, Keyboard::Space);
    sys.update(r, kDt);
    CHECK(sys.isActionDown(ActionId{42}));
    CHECK(!sys.isActionDown(ActionId{41}));
}

static void testNothingPressed()
{
    FakeInput in;
    InputSystem sys(in);
    rtype::client::bindDefaultControls(sys);
    Registry r;

    sys.update(r, kDt);
    CHECK(in.updates == 1);   // the system refreshes the device
    for (int a = 0; a < static_cast<int>(Action::Count); ++a) {
        CHECK(!sys.isActionDown(static_cast<Action>(a)));
        CHECK(!sys.isActionPressed(static_cast<Action>(a)));
        CHECK(!sys.isActionReleased(static_cast<Action>(a)));
    }
}

static void testDefaultBindings()
{
    class Case { public: Keyboard key; Action action; };
    const Case cases[] = {
        {Keyboard::Up, Action::MoveUp},       {Keyboard::W, Action::MoveUp},
        {Keyboard::Down, Action::MoveDown},   {Keyboard::S, Action::MoveDown},
        {Keyboard::Left, Action::MoveLeft},   {Keyboard::A, Action::MoveLeft},
        {Keyboard::Right, Action::MoveRight}, {Keyboard::D, Action::MoveRight},
        {Keyboard::Space, Action::Shoot},
        {Keyboard::Enter, Action::Select},    {Keyboard::Escape, Action::Back},
        {Keyboard::F11, Action::Fullscreen}, {Keyboard::V, Action::Talk},
    };

    for (const Case& c : cases) {
        FakeInput in;
        InputSystem sys(in);
        rtype::client::bindDefaultControls(sys);
        Registry r;

        in.press(c.key);
        sys.update(r, kDt);
        CHECK(sys.isActionDown(c.action));
        CHECK(sys.isActionPressed(c.action));
        // Only the bound action reacts.
        int downCount = 0;
        for (int a = 0; a < static_cast<int>(Action::Count); ++a)
            downCount += sys.isActionDown(static_cast<Action>(a)) ? 1 : 0;
        CHECK(downCount == 1);
    }
}

static void testPressHoldRelease()
{
    FakeInput in;
    InputSystem sys(in);
    rtype::client::bindDefaultControls(sys);
    Registry r;

    in.press(Keyboard::Space);
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::Shoot) && sys.isActionPressed(Action::Shoot));
    CHECK(!sys.isActionReleased(Action::Shoot));

    in.nextFrame();   // still held: pressed is a single-tick event
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::Shoot));
    CHECK(!sys.isActionPressed(Action::Shoot));

    in.release(Keyboard::Space);
    sys.update(r, kDt);
    CHECK(!sys.isActionDown(Action::Shoot));
    CHECK(sys.isActionReleased(Action::Shoot));

    in.nextFrame();
    sys.update(r, kDt);
    CHECK(!sys.isActionReleased(Action::Shoot));
}

static void testTwoKeysSameAction()
{
    FakeInput in;
    InputSystem sys(in);
    rtype::client::bindDefaultControls(sys);
    Registry r;

    in.press(Keyboard::Up);
    sys.update(r, kDt);
    in.nextFrame();
    in.press(Keyboard::W);   // second key while the first is held: the action does not restart
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::MoveUp));
    CHECK(!sys.isActionPressed(Action::MoveUp));

    in.nextFrame();
    in.release(Keyboard::Up);   // W still held: the action goes on
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::MoveUp));
    CHECK(!sys.isActionReleased(Action::MoveUp));

    in.nextFrame();
    in.release(Keyboard::W);
    sys.update(r, kDt);
    CHECK(!sys.isActionDown(Action::MoveUp));
    CHECK(sys.isActionReleased(Action::MoveUp));
}

static void testBindUnbind()
{
    FakeInput in;
    InputSystem sys(in);
    rtype::client::bindDefaultControls(sys);
    Registry r;

    sys.bind(Action::Shoot, Keyboard::Enter);
    in.press(Keyboard::Enter);
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::Shoot));

    in.nextFrame();
    in.release(Keyboard::Enter);
    sys.update(r, kDt);

    sys.unbind(Action::Shoot);
    in.nextFrame();
    in.press(Keyboard::Space);   // default key no longer bound
    in.press(Keyboard::Enter);
    sys.update(r, kDt);
    CHECK(!sys.isActionDown(Action::Shoot));

    sys.bind(Action::Shoot, Keyboard::K);
    in.press(Keyboard::K);
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::Shoot));
}

static void testRunsInScheduler()
{
    FakeInput in;
    Engine e;
    InputSystem& sys = e.scheduler().add<InputSystem>(Phase::Input, in);

    rtype::client::bindDefaultControls(sys);
    in.press(Keyboard::D);
    e.step(kDt);
    CHECK(in.updates >= 1);
    CHECK(sys.isActionDown(Action::MoveRight));
}

static void testGamepadBindings()
{
    class Case { public: PadButton button; Action action; };
    const Case cases[] = {
        {PadButton::DpadUp, Action::MoveUp}, {PadButton::LeftStickUp, Action::MoveUp},
        {PadButton::DpadDown, Action::MoveDown}, {PadButton::LeftStickDown, Action::MoveDown},
        {PadButton::DpadLeft, Action::MoveLeft}, {PadButton::LeftStickLeft, Action::MoveLeft},
        {PadButton::DpadRight, Action::MoveRight}, {PadButton::LeftStickRight, Action::MoveRight},
        {PadButton::West, Action::Shoot}, {PadButton::RightTrigger, Action::Shoot},
        {PadButton::East, Action::Back}, {PadButton::Start, Action::Back},
    };

    for (const Case& c : cases) {
        FakeInput in;
        InputSystem sys(in);
        rtype::client::bindDefaultControls(sys);
        Registry r;

        in.pressButton(c.button);
        sys.update(r, kDt);
        CHECK(sys.isActionDown(c.action) && sys.isActionPressed(c.action));
    }
    // South: shoots in game and selects in the menus.
    FakeInput in;
    InputSystem sys(in);
    rtype::client::bindDefaultControls(sys);
    Registry r;

    CHECK(sys.isGamepadConnected());
    in.pressButton(PadButton::South);
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::Shoot) && sys.isActionPressed(Action::Select));
    // unbind() also removes the buttons.
    sys.unbind(Action::Shoot);
    sys.update(r, kDt);
    CHECK(!sys.isActionDown(Action::Shoot));
    sys.bind(Action::Shoot, PadButton::North);
    in.pressButton(PadButton::North);
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::Shoot));
}

static void testSetKeys()
{
    FakeInput in;
    InputSystem sys(in);
    rtype::client::bindDefaultControls(sys);
    Registry r;

    sys.setKeys(Action::Shoot, {Keyboard::K});
    CHECK(sys.keys(Action::Shoot) == std::vector<Keyboard>{Keyboard::K});
    in.press(Keyboard::Space);
    sys.update(r, kDt);
    CHECK(!sys.isActionDown(Action::Shoot));
    in.press(Keyboard::K);
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::Shoot));
    // The buttons stay.
    sys.setKeys(Action::Shoot, {});
    in.nextFrame();
    in.pressButton(PadButton::South);
    sys.update(r, kDt);
    CHECK(sys.isActionDown(Action::Shoot));
}

static void testPressedKey()
{
    FakeInput in;
    InputSystem sys(in);
    rtype::client::bindDefaultControls(sys);
    Registry r;

    sys.update(r, kDt);
    CHECK(!sys.pressedKey());
    in.press(Keyboard::Q);
    sys.update(r, kDt);
    CHECK(sys.pressedKey() == Keyboard::Q);
}

static void testKeyNames()
{
    CHECK(keyName(Keyboard::A) == "A");
    CHECK(keyName(Keyboard::Num0) == "0");
    CHECK(keyName(Keyboard::F12) == "F12");
    CHECK(keyName(Keyboard::Numpad5) == "NUMPAD 5");
    CHECK(keyName(Keyboard::Space) == "SPACE");
    CHECK(keyName(Keyboard::LShift) == "LEFT SHIFT");
    CHECK(keyName(Keyboard::NonUsBackslash) == "< >");
    CHECK(keyName(Keyboard::BrowserHome) == "BROWSER HOME");   // the last one: the table follows the enum
    CHECK(keyName(Keyboard::Unknown) == "?" && keyName(Keyboard::Count) == "?");
    // Every key has its own name, read back in any case.
    for (int k = 1; k < static_cast<int>(Keyboard::Count); ++k)
        CHECK(keyFromName(keyName(static_cast<Keyboard>(k))) == static_cast<Keyboard>(k));
    CHECK(keyFromName("space") == Keyboard::Space);
    CHECK(!keyFromName("nope") && !keyFromName("?"));
}

int main()
{
    testEnumLayout();
    testNoActionByDefault();
    testNothingPressed();
    testDefaultBindings();
    testPressHoldRelease();
    testTwoKeysSameAction();
    testBindUnbind();
    testRunsInScheduler();
    testGamepadBindings();
    testSetKeys();
    testPressedKey();
    testKeyNames();
    return TEST_MAIN_END();
}
