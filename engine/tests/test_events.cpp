/*
** R-Type
** File description:
** test_events
*/

#include "Engine.hpp"
#include "CollisionSystem.hpp"
#include "events/EventBus.hpp"
#include "TestUtils.hpp"
#include <memory>
#include <string>
#include <thread>
#include <vector>

// EventBus of the engine: publish now, post for the next dispatch, by type.

class Hit { public: int damage; };
class Said { public: std::string text; };

static void testPublish()
{
    EventBus bus;
    std::vector<int> received;
    int said = 0;

    bus.publish(Hit{1});   // nobody listens: nothing happens
    const EventBus::Subscription first = bus.subscribe<Hit>([&](const Hit &hit) { received.push_back(hit.damage); });
    bus.subscribe<Hit>([&](const Hit &hit) { received.push_back(hit.damage * 10); });
    bus.subscribe<Said>([&](const Said &) { ++said; });

    bus.publish(Hit{2});
    CHECK((received == std::vector<int>{2, 20}));   // in the order they subscribed
    CHECK(said == 0);                              // only the handlers of its type
    bus.unsubscribe(first);
    bus.publish(Hit{3});
    CHECK((received == std::vector<int>{2, 20, 30}));
}

static void testPost()
{
    EventBus bus;
    std::vector<std::string> received;

    bus.subscribe<Said>([&](const Said &said) {
        received.push_back(said.text);
        if (said.text == "a")
            bus.post(Said{"from a handler"});   // waits for the next dispatch
    });
    bus.post(Said{"a"});
    bus.post(Said{"b"});
    CHECK(received.empty());   // nothing before dispatch()
    CHECK(bus.pending() == 2);
    bus.dispatch();
    CHECK((received == std::vector<std::string>{"a", "b"}));
    CHECK(bus.pending() == 1);
    bus.dispatch();
    CHECK(received.back() == "from a handler");
    bus.clear();
    bus.post(Said{"c"});
    bus.dispatch();
    CHECK(received.size() == 3);   // no handler left
}

static void testPostFromThreads()
{
    EventBus bus;
    int total = 0;

    bus.subscribe<Hit>([&](const Hit &hit) { total += hit.damage; });
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&bus]() {
            for (int i = 0; i < 1000; ++i)
                bus.post(Hit{1});
        });
    for (std::thread &thread : threads)
        thread.join();
    bus.dispatch();
    CHECK(total == 4000);
}

// The Engine dispatches at each step; the CollisionSystem publishes its collisions on it.
static void testEngine()
{
    Engine engine;
    int posted = 0;
    int collisions = 0;

    engine.events().subscribe<Hit>([&](const Hit &) { ++posted; });
    engine.events().subscribe<CollisionEvent>([&](const CollisionEvent &hit) {
        ++collisions;
        CHECK(hit.layerA == 1 && hit.layerB == 2);
    });
    CollisionSystem &physics = engine.scheduler().add<CollisionSystem>(Phase::Physics);
    physics.allow(1, 2);
    physics.publishTo(&engine.events());

    Registry &registry = engine.registry();
    EntityHandle a = registry.createEntity();
    EntityHandle b = registry.createEntity();
    registry.addComponent(a, std::make_unique<Rigidbody2D>(AABB{0.f, 0.f, 10.f, 10.f}, 2));
    registry.addComponent(b, std::make_unique<Rigidbody2D>(AABB{5.f, 5.f, 10.f, 10.f}, 1));

    engine.events().post(Hit{1});
    engine.step(Clock::Duration{1.0f / 60.0f});
    CHECK(posted == 1);
    CHECK(collisions == 1);
}

int main()
{
    testPublish();
    testPost();
    testPostFromThreads();
    testEngine();
    return TEST_MAIN_END();
}
