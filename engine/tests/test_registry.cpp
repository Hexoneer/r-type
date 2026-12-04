/*
** R-Type
** File description:
** test_registry
*/

#include "Registry.hpp"
#include "TestUtils.hpp"

class Pos : public IComponents {
public:
    float x, y;
    Pos(float x, float y) : x(x), y(y) {}
};

class Vel : public IComponents {
public:
    float dx;
    explicit Vel(float dx) : dx(dx) {}
};

static Pos* pos(Registry& r, EntityHandle h)
{
    return static_cast<Pos*>(r.getComponent(h, typeid(Pos)));
}

static void testLifecycle()
{
    Registry r;
    EntityHandle a = r.createEntity();
    EntityHandle b = r.createEntity();

    CHECK(a != b);
    CHECK(r.isAlive(a) && r.isAlive(b));
    CHECK(r.entityCount() == 2);

    r.destroyEntity(a);
    CHECK(!r.isAlive(a));
    CHECK(r.getEntity(a) == nullptr);
    CHECK(r.entityCount() == 1);

    r.destroyEntity(a);                  // double destruction : sans effet
    CHECK(r.entityCount() == 1);
}

static void testIdReuseAndGeneration()
{
    Registry r;
    EntityHandle a = r.createEntity();

    r.addComponent(a, std::make_unique<Pos>(1, 2));
    r.destroyEntity(a);

    EntityHandle c = r.createEntity();
    CHECK(c.id == a.id);                 // id réutilisé
    CHECK(c.generation == a.generation + 1);
    CHECK(!r.isAlive(a));                // l'ancien handle reste invalide
    CHECK(r.isAlive(c));
    CHECK(!r.hasComponent(c, typeid(Pos)));   // aucun composant hérité de l'ancienne entité
    CHECK(r.addComponent(a, std::make_unique<Pos>(0, 0)) == nullptr);   // handle périmé
}

static void testComponents()
{
    Registry r;
    EntityHandle a = r.createEntity();

    CHECK(!r.hasComponent(a, typeid(Pos)));
    CHECK(r.getComponent(a, typeid(Pos)) == nullptr);

    r.addComponent(a, std::make_unique<Pos>(1, 2));
    r.addComponent(a, std::make_unique<Vel>(5));
    CHECK(r.hasComponent(a, typeid(Pos)) && r.hasComponent(a, typeid(Vel)));
    CHECK(pos(r, a)->y == 2);

    r.addComponent(a, std::make_unique<Pos>(9, 9));   // remplace le Pos existant
    CHECK(pos(r, a)->x == 9);

    r.removeComponent(a, typeid(Vel));
    CHECK(!r.hasComponent(a, typeid(Vel)));
    CHECK(r.hasComponent(a, typeid(Pos)));

    CHECK(r.addComponent(a, std::unique_ptr<Pos>()) == nullptr);
}

static void testHandleSurvivesReallocation()
{
    Registry r;
    EntityHandle a = r.createEntity();

    r.addComponent(a, std::make_unique<Pos>(3, 4));
    for (int i = 0; i < 1000; ++i)       // force plusieurs réallocations du tableau d'entités
        r.createEntity();
    CHECK(r.isAlive(a));
    CHECK(pos(r, a) && pos(r, a)->x == 3);
}

static void testQuery()
{
    Registry r;
    EntityHandle a = r.createEntity();
    EntityHandle b = r.createEntity();
    EntityHandle c = r.createEntity();

    r.addComponent(a, std::make_unique<Pos>(0, 0));
    r.addComponent(a, std::make_unique<Vel>(1));
    r.addComponent(b, std::make_unique<Pos>(0, 0));
    r.addComponent(c, std::make_unique<Vel>(1));

    auto both = r.getEntitiesWith({typeid(Pos), typeid(Vel)});
    CHECK(both.size() == 1 && both[0] == a);
    CHECK(r.getEntitiesWith({typeid(Pos)}).size() == 2);
    CHECK(r.getEntitiesWith({}).size() == 3);

    r.destroyEntity(b);
    CHECK(r.getEntitiesWith({typeid(Pos)}).size() == 1);   // les entités mortes sont ignorées
}

static void testTypedApi()
{
    Registry r;
    EntityHandle a = r.createEntity();
    EntityHandle b = r.createEntity();
    EntityHandle c = r.createEntity();

    r.emplaceComponent<Pos>(a, 1.f, 2.f);
    r.emplaceComponent<Vel>(a, 5.f);
    r.emplaceComponent<Pos>(b, 3.f, 4.f);
    r.emplaceComponent<Vel>(c, 7.f);

    CHECK(r.getComponent<Pos>(a)->y == 2);
    CHECK(r.hasComponent<Vel>(a) && !r.hasComponent<Vel>(b));
    CHECK(r.getArray<Pos>().has(a.id) && r.getArray<Pos>().size() == 2);

    int visited = 0;
    r.each<Pos, Vel>([&](EntityHandle h, Pos& p, Vel& v) {
        CHECK(h == a);
        CHECK(p.x == 1 && v.dx == 5);
        ++visited;
    });
    CHECK(visited == 1);

    r.destroyEntity(a);
    visited = 0;
    r.each<Pos>([&](EntityHandle, Pos&) { ++visited; });
    CHECK(visited == 1);          // seule b reste
    r.removeComponent<Pos>(b);
    CHECK(!r.hasComponent<Pos>(b));
}

static void testCreateWithId()
{
    Registry r;
    EntityHandle h = r.createEntityWithId(500, 3);

    CHECK(h.id == 500 && h.generation == 3);
    CHECK(r.isAlive(h));
    CHECK(r.entityCount() == 1);        // les slots intermédiaires ne comptent pas

    EntityHandle n = r.createEntity();  // ne doit pas réattribuer 500
    CHECK(n.id != 500);

    r.addComponent(h, std::make_unique<Pos>(1, 1));
    EntityHandle again = r.createEntityWithId(500, 4);   // l'id existe déjà : remplacé
    CHECK(again.generation == 4);
    CHECK(!r.isAlive(h));
    CHECK(!r.hasComponent(again, typeid(Pos)));
}

static void testClear()
{
    Registry r;
    EntityHandle a = r.createEntity();

    r.addComponent(a, std::make_unique<Pos>(0, 0));
    r.clear();
    CHECK(r.entityCount() == 0);
    CHECK(!r.isAlive(a));
}

int main()
{
    testLifecycle();
    testIdReuseAndGeneration();
    testComponents();
    testHandleSurvivesReallocation();
    testQuery();
    testTypedApi();
    testCreateWithId();
    testClear();
    return TEST_MAIN_END();
}
