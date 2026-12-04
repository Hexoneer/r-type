/*
** R-Type
** File description:
** test_collision
*/

#include "CollisionSystem.hpp"
#include "Engine.hpp"
#include "TestUtils.hpp"

static const Clock::Duration kDt{1.0f / 60.0f};

// Layers are plain numbers chosen by the game.
enum : int { Player = 0, Missile = 1, Monster = 2 };

static EntityHandle spawn(Registry& r, AABB box, int layer)
{
    EntityHandle h = r.createEntity();
    r.addComponent(h, std::make_unique<Rigidbody2D>(box, layer));
    return h;
}

static void testAABB()
{
    AABB a{0, 0, 10, 10};
    CHECK(a.intersects({5, 5, 10, 10}));
    CHECK(a.intersects({2, 2, 2, 2}));
    CHECK(!a.intersects({10, 0, 5, 5}));   // touching edge
    CHECK(!a.intersects({0, 10, 5, 5}));
    CHECK(!a.intersects({20, 20, 5, 5}));
    CHECK(a.contains(0, 0) && a.contains(9.9f, 9.9f));
    CHECK(!a.contains(10, 5) && !a.contains(-0.1f, 5));
}

static void testParts()
{
    Registry r;
    CollisionSystem sys;
    sys.allow(Missile, Monster);
    // C-shaped monster: outer box 100x100, parts = top bar and right bar, the bottom-left is empty.
    EntityHandle boss = spawn(r, {0, 0, 100, 100}, Monster);
    static_cast<Rigidbody2D*>(r.getComponent(boss, typeid(Rigidbody2D)))->parts = {{0, 0, 100, 20}, {80, 0, 20, 100}};

    EntityHandle shot = spawn(r, {30, 50, 10, 10}, Missile);   // in the outer box, in the empty part
    // Fetched after the last spawn: adding an entity may move the components.
    auto* body = static_cast<Rigidbody2D*>(r.getComponent(boss, typeid(Rigidbody2D)));
    auto* shotBody = static_cast<Rigidbody2D*>(r.getComponent(shot, typeid(Rigidbody2D)));
    sys.update(r, kDt);
    CHECK(sys.collisions().empty());

    shotBody->setPosition(30, 10);   // touches the top bar
    sys.update(r, kDt);
    CHECK(sys.collisions().size() == 1);

    shotBody->setPosition(85, 70);   // right bar
    sys.update(r, kDt);
    CHECK(sys.collisions().size() == 1);

    body->setPosition(200, 0);   // the parts follow the outer box
    shotBody->setPosition(230, 50);
    sys.update(r, kDt);
    CHECK(sys.collisions().empty());
    shotBody->setPosition(230, 10);
    sys.update(r, kDt);
    CHECK(sys.collisions().size() == 1);
}

static void testRules()
{
    CollisionSystem sys;
    CHECK(!sys.isAllowed(Player, Monster));   // nothing collides by default
    sys.allow(Monster, Player);
    CHECK(sys.isAllowed(Player, Monster) && sys.isAllowed(Monster, Player));
    CHECK(!sys.isAllowed(Player, Missile));
    CHECK(!sys.isAllowed(Player, Player));
    sys.allow(Player, Player);
    CHECK(sys.isAllowed(Player, Player));
}

static void testDetection()
{
    Registry r;
    CollisionSystem sys;
    sys.allow(Missile, Monster);
    sys.allow(Player, Monster);
    EntityHandle monster = spawn(r, {10, 10, 20, 20}, Monster);
    EntityHandle missile = spawn(r, {25, 15, 5, 5}, Missile);
    spawn(r, {200, 200, 5, 5}, Missile);

    sys.update(r, kDt);
    CHECK(sys.collisions().size() == 1);
    CHECK(sys.collisions()[0].a == missile);   // normalised: missile first
    CHECK(sys.collisions()[0].b == monster);
    CHECK(sys.collisions()[0].layerA == Missile);
}

static void testNoFriendlyFire()
{
    Registry r;
    CollisionSystem sys;
    sys.allow(Missile, Monster);
    sys.allow(Player, Monster);
    spawn(r, {0, 0, 10, 10}, Missile);
    spawn(r, {0, 0, 10, 10}, Player);
    sys.update(r, kDt);
    CHECK(sys.collisions().empty());
}

static void testMovingAndReset()
{
    Registry r;
    CollisionSystem sys;
    sys.allow(Missile, Monster);
    sys.allow(Player, Monster);
    EntityHandle a = spawn(r, {0, 0, 10, 10}, Player);
    spawn(r, {50, 0, 10, 10}, Monster);

    sys.update(r, kDt);
    CHECK(sys.collisions().empty());

    static_cast<Rigidbody2D*>(r.getComponent(a, typeid(Rigidbody2D)))->setPosition(45, 0);
    sys.update(r, kDt);
    CHECK(sys.collisions().size() == 1);
    sys.update(r, kDt);   // results do not accumulate across ticks
    CHECK(sys.collisions().size() == 1);

    static_cast<Rigidbody2D*>(r.getComponent(a, typeid(Rigidbody2D)))->setPosition(0, 0);
    sys.update(r, kDt);
    CHECK(sys.collisions().empty());
}

static void testDestroyedIgnored()
{
    Registry r;
    CollisionSystem sys;
    sys.allow(Missile, Monster);
    sys.allow(Player, Monster);
    EntityHandle a = spawn(r, {0, 0, 10, 10}, Player);
    spawn(r, {0, 0, 10, 10}, Monster);
    r.destroyEntity(a);
    sys.update(r, kDt);
    CHECK(sys.collisions().empty());
}

static void testRunsInScheduler()
{
    Engine e;
    CollisionSystem& sys = e.scheduler().add<CollisionSystem>(Phase::Physics);
    sys.allow(Player, Monster);
    spawn(e.registry(), {0, 0, 10, 10}, Player);
    spawn(e.registry(), {5, 5, 10, 10}, Monster);
    spawn(e.registry(), {8, 8, 10, 10}, Monster);
    e.step(kDt);
    CHECK(sys.collisions().size() == 2);
}

int main()
{
    testAABB();
    testParts();
    testRules();
    testDetection();
    testNoFriendlyFire();
    testMovingAndReset();
    testDestroyedIgnored();
    testRunsInScheduler();
    return TEST_MAIN_END();
}
