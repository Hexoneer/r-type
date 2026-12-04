/*
** R-Type
** File description:
** test_script_game
*/

// The Logic systems of the server written in Python (scripts/*.py) against the real gamelogic.
#include "GameLogic/gamelogic.hpp"
#include "scripting/GameBindings.hpp"
#include "CollisionSystem.hpp"
#include "ScriptSystem.hpp"
#include "Rigidbody2D.hpp"
#include "Velocity.hpp"
#include "components/Gun.hpp"
#include "components/Life.hpp"
#include "TestUtils.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <utility>
#include <vector>

static const Clock::Duration kDt{0.1f};

static const Rigidbody2D& body(Registry& r, EntityHandle h)
{
    return *r.getComponent<Rigidbody2D>(h);
}

int main()
{
    Registry r;
    gamelogic game(RTYPE_ENTITIES_FILE, RTYPE_SCENE_FILE);
    GameBindingSystem bind(game);
    ScriptSystem sys(RTYPE_SCRIPTS_DIR);

    // The rules of the game.json next to entities.json.
    CHECK(game.rules().fieldWidth == 1280.f && game.rules().fieldHeight == 720.f);
    CHECK(game.rules().lives == 3 && game.rules().playerEntity == "Player" && game.rules().missile == "Missile");
    CHECK(GameRules::pathNextTo("a/b/entities.json") == "a/b/game.json" && GameRules::pathNextTo("entities.json") == "game.json");
    {
        const std::string bad = (std::filesystem::temp_directory_path() / "rtype_bad_game.json").string();
        bool refused = false;

        std::ofstream(bad, std::ios::trunc) << R"({"player": {"lives": 0}})";
        try {
            GameRules::load(bad);
        } catch (const std::runtime_error&) {
            refused = true;
        }
        CHECK(refused);
        std::filesystem::remove(bad);
    }

    // The scripts of the level scene, as a Room runs them.
    const Scene level = Scene::load(RTYPE_SCENE_FILE);
    const std::vector<std::string> logic = sceneScripts(level, "logic", RTYPE_SCRIPTS_DIR);
    CHECK(!logic.empty());
    // A missing group is empty; a script without its file or a list of the wrong type is refused.
    CHECK(sceneScripts(level, "nothing", RTYPE_SCRIPTS_DIR).empty());
    {
        Scene broken = level;
        bool threw = false;

        broken.data["scripts"]["logic"].push_back("no_such_script");
        try { sceneScripts(broken, "logic", RTYPE_SCRIPTS_DIR); } catch (const std::runtime_error &) { threw = true; }
        CHECK(threw);
        threw = false;
        broken.data["scripts"]["logic"] = "wave_system";
        try { sceneScripts(broken, "logic", RTYPE_SCRIPTS_DIR); } catch (const std::runtime_error &) { threw = true; }
        CHECK(threw);
    }
    // The map and its boss have their own worlds below: here the ship stays still for long, a wall
    // of the scrolling map would end up killing it.
    for (const std::string& s : logic)
        if (s != "stage_system" && s != "boss_system")
            r.emplaceComponent<Script>(r.createEntity(), s);
    game.addPlayer(r, 0);

    auto step = [&](int n) {
        for (int i = 0; i < n; ++i) {
            bind.update(r, kDt);
            sys.update(r, kDt);
        }
    };
    EntityHandle ship = *game.player(0);
    float x = body(r, ship).box.x;

    game.setInput(0, rtype::protocol::KEY_RIGHT);
    step(1);
    CHECK(body(r, ship).box.x == x + 60.f);   // 600 u/s * 0.1 s

    game.setInput(0, rtype::protocol::KEY_UP | rtype::protocol::KEY_LEFT);
    step(100);
    CHECK(body(r, ship).box.x == 0.f);   // clamped to the field
    CHECK(body(r, ship).box.y == 0.f);

    game.setInput(0, rtype::protocol::KEY_SHOOT);
    step(1);
    CHECK(game.takeSpawned().size() > 1);   // the ship, then a missile
    step(20);
    game.takeSpawned();

    // A wave after the pause: monsters appear, then they leave the field on the left. The next wave
    // waits for the last monster to leave, whose speed depends on the monsters picked: up to 20 s.
    game.setInput(0, 0);
    bool spawned = false;
    for (int i = 0; i < 200 && !spawned; ++i) {
        step(1);
        spawned = !game.takeSpawned().empty();
    }
    CHECK(spawned);
    step(300);
    CHECK(r.entityCount() > 0);
    for (EntityHandle h : r.getEntitiesWith({typeid(Script)}))
        CHECK(!r.getComponent<Script>(h)->failed);

    // KEY_PAUSE: the room stops (Room's PauseSystem), the scripts do not see it as a key.
    game.setInput(0, rtype::protocol::KEY_PAUSE | rtype::protocol::KEY_RIGHT);
    CHECK(game.paused());
    CHECK(game.keys(0) == rtype::protocol::KEY_RIGHT);
    CHECK(game.status().players.at(0).paused);
    {
        rtype::protocol::GameStatusMsg status = game.status();
        rtype::protocol::BinaryWriter w;

        status.serialize(w);
        rtype::protocol::BinaryReader rd(w.getData().data(), w.getData().size());
        CHECK(rtype::protocol::GameStatusMsg::deserialize(rd) == status);
    }
    game.setInput(0, 0);
    CHECK(!game.paused());

    // The player dies: the Python GameState respawns them after the delay.
    game.killPlayer(r, 0);
    CHECK(!game.player(0));
    step(30);
    CHECK(game.player(0).has_value());

    // The walls of the map (scenes/walls/rtype-stage1.json), alone in a world: the ground at the bottom.
    {
        Registry world;
        gamelogic walled(RTYPE_ENTITIES_FILE, RTYPE_SCENE_FILE);
        GameBindingSystem walledBind(walled);
        ScriptSystem stage(RTYPE_SCRIPTS_DIR);
        auto tick = [&](int n) {
            for (int i = 0; i < n; ++i) {
                walledBind.update(world, kDt);
                stage.update(world, kDt);
            }
        };

        world.emplaceComponent<Script>(world.createEntity(), "stage_system");
        walled.addPlayer(world, 0);
        tick(1);
        // The map of the level ("stage" of scenes/level1.json), on the layer decor, scrolls left.
        std::optional<EntityHandle> map;
        for (EntityHandle h : world.getEntitiesWith({typeid(Rigidbody2D)}))
            if (walled.nameOf(world, h) == "Stage1")
                map = h;
        CHECK(map.has_value());
        if (map) {
            const float before = world.getComponent<Rigidbody2D>(*map)->box.x;
            tick(1);
            CHECK(world.getComponent<Rigidbody2D>(*map)->box.x < before);
            CHECK(world.getComponent<Rigidbody2D>(*map)->layer == walled.layer("decor"));
        }
        EntityHandle ship = *walled.player(0);
        const int lives = walled.lives(0);

        world.getComponent<Life>(ship)->invincible = 0.f;
        tick(1);
        CHECK(walled.lives(0) == lives);   // in the space: nothing
        world.getComponent<Rigidbody2D>(ship)->box.y = walled.rules().fieldHeight - 20.f;
        tick(1);
        CHECK(walled.lives(0) == lives - 1 && !walled.player(0));   // crashed into the ground

        walled.spawnMissile(world, 0, 300.f, walled.rules().fieldHeight - 20.f);
        const std::size_t withShot = world.entityCount();
        tick(1);
        CHECK(world.entityCount() == withShot - 1);   // the shot stopped by the ground
    }

    // scripts/cheats.py: the commands queued by NetReceiveSystem run on the game and answer to the player.
    game.takeSays();
    game.queueCheat(0, "lives 7");
    game.queueCheat(0, "score 500");
    game.queueCheat(0, "god");
    game.queueCheat(0, "spawn TrashMob 3");
    game.queueCheat(0, "nope");
    step(1);
    CHECK(game.lives(0) == 7);
    CHECK(game.score(0) >= 500);
    CHECK(r.getComponent<Life>(*game.player(0))->invincible > 1000.f);
    CHECK(game.takeSays().size() == 5);   // one answer each, the unknown cheat too
    game.queueCheat(0, "killall");
    step(1);
    CHECK(game.takeSays().size() == 1);
    for (EntityHandle h : r.getEntitiesWith({typeid(Script)}))
        CHECK(!r.getComponent<Script>(h)->failed);

    // scripts/weapons.py and bonus_system.py, through the bonus cheat: the first crystal brings the
    // Force in front of the ship with its laser, the same color levels it up (to the last level),
    // another color changes the laser at the same level; Bits (2 at most) and speed-ups.
    {
        auto count = [&](const std::string& name) {
            std::size_t n = 0;
            for (EntityHandle h : r.getEntitiesWith({typeid(Rigidbody2D)}))
                n += game.nameOf(r, h) == name;
            return n;
        };
        auto cheat = [&](const std::string& text) {
            game.queueCheat(0, text);
            step(2);   // the cheat, then the pods placed by bonus_system
        };

        game.takeSays();
        cheat("bonus RedCrystal");
        CHECK(game.value("player0.force") == 1.f && game.value("player0.laser") == 2.f && game.value("player0.level") == 1.f);
        CHECK(count("Force") == 1);
        const Rigidbody2D& ship = body(r, *game.player(0));
        for (EntityHandle h : r.getEntitiesWith({typeid(Rigidbody2D)}))
            if (game.nameOf(r, h) == "Force")
                CHECK(body(r, h).box.x > ship.box.x + ship.box.w - 1.f);   // in front of the ship
        cheat("bonus RedCrystal");
        CHECK(game.value("player0.level") == 2.f);
        cheat("bonus RedCrystal");
        CHECK(game.value("player0.level") == 2.f);
        cheat("bonus BlueCrystal");
        CHECK(game.value("player0.laser") == 1.f && game.value("player0.level") == 2.f);
        cheat("bonus BitItem");
        cheat("bonus BitItem");
        cheat("bonus BitItem");
        CHECK(game.value("player0.bits") == 2.f && count("Bit") == 2);
        cheat("bonus SpeedItem");
        CHECK(r.getComponent<Velocity>(*game.player(0))->speed == 750.f);   // 600 + 25 %
        cheat("bonus Nothing");
        CHECK(game.takeSays().size() == 9);   // one line per item, the list of the items for a wrong one

        // The reflect laser: the missile and the two diagonals, plus the missile of the Force.
        game.setInput(0, rtype::protocol::KEY_DOWN);
        step(5);
        game.setInput(0, rtype::protocol::KEY_SHOOT);
        step(1);
        game.setInput(0, 0);
        CHECK(count("ReflectUp") >= 1 && count("ReflectDown") >= 1 && count("Missile") >= 2);

        // Dead: everything is lost; a new game would clear the values too (gamelogic::restart).
        game.killPlayer(r, 0);
        step(1);
        CHECK(game.value("player0.force") == 0.f && game.value("player0.bits") == 0.f && count("Force") == 0 && count("Bit") == 0);
        step(30);
        CHECK(game.player(0).has_value() && r.getComponent<Velocity>(*game.player(0))->speed == 600.f);
        for (EntityHandle h : r.getEntitiesWith({typeid(Script)}))
            CHECK(!r.getComponent<Script>(h)->failed);
    }

    // scripts/physics/hit_system.py: a missile hits a monster right after the CollisionSystem.
    {
        Registry world;
        gamelogic hits(RTYPE_ENTITIES_FILE, RTYPE_SCENE_FILE);
        GameBindingSystem hitBind(hits);
        CollisionSystem collisions;
        ScriptSystem physics(RTYPE_SCRIPTS_DIR, "physics");

        // As a Room: the pairs of layers that collide come from entities.json.
        physics::allowCollisions(collisions, hits.entities());
        CHECK(collisions.isAllowed(hits.layer("monster"), hits.layer("missile")));
        CHECK(!collisions.isAllowed(hits.layer("player"), hits.layer("missile")));
        hitBind.setCollisions(collisions);
        for (const std::string& s : sceneScripts(level, "physics", std::string(RTYPE_SCRIPTS_DIR) + "/physics"))
            world.emplaceComponent<Script>(world.createEntity(), "physics." + s, "physics");
        hits.addPlayer(world, 0);
        hits.spawnMob(world, 500.f, 300.f);
        hits.spawnMissile(world, 0, 500.f, 300.f);
        hits.takeSpawned();
        const std::size_t before = world.entityCount();

        for (int i = 0; i < 2; ++i) {   // the 1st tick collides, the 2nd finds nothing more
            hitBind.update(world, kDt);
            collisions.update(world, kDt);
            physics.update(world, kDt);
        }
        CHECK(hits.score(0) == 100);                 // the Reward of the monster goes to the shooter
        // The missile and the monster are gone; the monster may have dropped an item (weapons.drop).
        std::size_t items = 0;
        for (EntityHandle h : world.getEntitiesWith({typeid(Rigidbody2D)}))
            items += world.getComponent<Rigidbody2D>(h)->layer == hits.layer("bonus");
        CHECK(world.entityCount() == before - 2 + items);

        // The helix laser pierces: both monsters are hit, once each, and the shot goes on.
        auto tick = [&] {
            hitBind.update(world, kDt);
            collisions.update(world, kDt);
            physics.update(world, kDt);
        };
        EntityHandle helix = hits.spawnShot(world, 0, "Helix", 600.f, 300.f);
        hits.spawnEntity(world, "Tank", 600.f, 290.f);
        hits.spawnEntity(world, "Tank", 640.f, 290.f);
        tick();
        tick();
        std::size_t hurt = 0;
        for (EntityHandle h : world.getEntitiesWith({typeid(Life)}))
            hurt += hits.nameOf(world, h) == "Tank" && world.getComponent<Life>(h)->hp == 4;
        CHECK(hurt == 2 && world.isAlive(helix));
        world.destroyEntity(helix);

        // A Force blocks an enemy missile.
        EntityHandle force = hits.spawnShot(world, 0, "Force", 900.f, 600.f);
        EntityHandle shot = hits.spawnEnemyMissile(world, 900.f, 600.f);
        tick();
        CHECK(world.isAlive(force) && !world.isAlive(shot));
        for (EntityHandle h : world.getEntitiesWith({typeid(Script)}))
            CHECK(!world.getComponent<Script>(h)->failed);
    }
    // scripts/boss_system.py: at the end of the map comes the boss; beaten, the map starts again.
    {
        Registry world;
        gamelogic level(RTYPE_ENTITIES_FILE, RTYPE_SCENE_FILE);
        GameBindingSystem levelBind(level);
        ScriptSystem scripts(RTYPE_SCRIPTS_DIR);
        auto tick = [&](int n) {
            for (int i = 0; i < n; ++i) {
                levelBind.update(world, kDt);
                scripts.update(world, kDt);
            }
        };
        auto find = [&](const std::string &name) -> std::optional<EntityHandle> {
            for (EntityHandle h : world.getEntitiesWith({typeid(Rigidbody2D)}))
                if (level.nameOf(world, h) == name)
                    return h;
            return std::nullopt;
        };

        world.emplaceComponent<Script>(world.createEntity(), "stage_system");
        world.emplaceComponent<Script>(world.createEntity(), "boss_system");
        world.emplaceComponent<Script>(world.createEntity(), "enemy_shoot_system");
        level.addPlayer(world, 0);

        tick(1);
        CHECK(level.value("stage_end") == 0.f && !find("Dobkeratops"));
        // The end of the map: stage_end, then the boss after its arrival delay.
        world.getComponent<Rigidbody2D>(*find("Stage1"))->box.x = -100000.f;
        tick(1);
        CHECK(level.value("stage_end") == 1.f);
        level.takeSays();
        tick(25);
        const std::optional<EntityHandle> boss = find("Dobkeratops");
        CHECK(boss.has_value());
        CHECK(level.takeSays().empty());       // no chat message: the bar tells it
        CHECK(level.status().boss == 100);     // its full bar
        if (boss) {
            // Its phases (entities.json): the second one from 60 % of its life, the third from 30 %.
            CHECK(level.value("boss_phase") == 0.f);
            world.getComponent<Life>(*boss)->hp /= 2;
            level.takeSpawned();
            // A very short tick: the missiles of the ring have no time to leave the field.
            levelBind.update(world, Clock::Duration{0.001f});
            scripts.update(world, Clock::Duration{0.001f});
            CHECK(level.status().boss == 50);
            // The phase starts with its "enter_shot": a ring of 12 missiles, fired once.
            CHECK(level.value("boss_phase") == 1.f && level.value("boss_phase_shot") == 0.f);
            CHECK(level.takeSpawned().size() >= 12);
            CHECK(world.getComponent<Gun>(*boss)->min == 0.5f && world.getComponent<Gun>(*boss)->max == 0.9f);
            CHECK(world.getComponent<Life>(*boss)->invincible > 0.f);   // a moment to see the change
            world.getComponent<Life>(*boss)->hp = 10;
            tick(1);
            CHECK(level.value("boss_phase") == 2.f);
            level.destroy(world, *boss);
            tick(1);
            CHECK(level.status().boss == 0);
            CHECK(level.takeSays().empty());
            CHECK(!level.takeLevelDone());
            tick(55);
            CHECK(level.takeLevelDone());          // the Room goes on with the next level

            // What the Room does then: the world cleared, the ship back at its start, lives and score kept.
            level.addScore(0, 1234);
            const int lives = level.lives(0);
            const uint32_t round = level.round();
            world.getComponent<Rigidbody2D>(*level.player(0))->box.x = 900.f;
            level.nextLevel(world, "scenes/level2.json");
            CHECK(!find("Stage1") && level.player(0).has_value());
            CHECK(world.getComponent<Rigidbody2D>(*level.player(0))->box.x == 100.f);
            CHECK(level.lives(0) == lives && level.score(0) >= 1234 && level.round() == round + 1);
            CHECK(level.sceneFile() == "scenes/level2.json" && level.value("stage_end") == 0.f);
        }
        for (EntityHandle h : world.getEntitiesWith({typeid(Script)}))
            CHECK(!world.getComponent<Script>(h)->failed);
    }

    // The boss cheat (cheats.py, boss_system.py): any boss of entities.json comes at once, here one that no level
    // uses; beaten, the level goes on (no level change), its own boss still to come at the end of the map.
    {
        Registry world;
        gamelogic level(RTYPE_ENTITIES_FILE, RTYPE_SCENE_FILE);
        GameBindingSystem levelBind(level);
        ScriptSystem scripts(RTYPE_SCRIPTS_DIR);
        auto tick = [&](int n) {
            for (int i = 0; i < n; ++i) {
                levelBind.update(world, kDt);
                scripts.update(world, kDt);
            }
        };
        auto find = [&](const std::string &name) -> std::optional<EntityHandle> {
            for (EntityHandle h : world.getEntitiesWith({typeid(Rigidbody2D)}))
                if (level.nameOf(world, h) == name)
                    return h;
            return std::nullopt;
        };

        for (const char *script : {"stage_system", "boss_system", "cheats"})
            world.emplaceComponent<Script>(world.createEntity(), script);
        level.addPlayer(world, 0);
        tick(1);
        level.queueCheat(0, "boss Nothing");
        level.queueCheat(0, "boss Battleship");
        tick(3);   // the cheat, the boss coming, its first move (its life to the clients)
        CHECK(level.takeSays().size() == 2);
        const std::optional<EntityHandle> ship = find("Battleship");
        CHECK(ship.has_value() && level.value("stage_end") == 0.f && level.status().boss == 100);
        if (ship)
            level.destroy(world, *ship);
        tick(80);   // more than the CLEAR_DELAY of a level boss
        CHECK(!level.takeLevelDone() && level.status().boss == 0 && !find("Dobkeratops"));
        for (EntityHandle h : world.getEntitiesWith({typeid(Script)}))
            CHECK(!world.getComponent<Script>(h)->failed);
    }

    // The end of the map of level 1 is closed by a wall: a monster arriving behind it crosses it after a while
    // (mob_system), and one that cannot leave is destroyed after LEFTOVER_TIME (boss_system): the boss comes.
    for (const bool frozen : {false, true}) {
        Registry world;
        gamelogic level(RTYPE_ENTITIES_FILE, RTYPE_SCENE_FILE);
        GameBindingSystem levelBind(level);
        ScriptSystem scripts(RTYPE_SCRIPTS_DIR);
        auto tick = [&](int n) {
            for (int i = 0; i < n; ++i) {
                levelBind.update(world, kDt);
                scripts.update(world, kDt);
            }
        };
        auto find = [&](const std::string &name) -> std::optional<EntityHandle> {
            for (EntityHandle h : world.getEntitiesWith({typeid(Rigidbody2D)}))
                if (level.nameOf(world, h) == name)
                    return h;
            return std::nullopt;
        };

        for (const char *script : {"stage_system", "mob_system", "boss_system"})
            world.emplaceComponent<Script>(world.createEntity(), script);
        level.addPlayer(world, 0);
        tick(1);
        world.getComponent<Rigidbody2D>(*find("Stage1"))->box.x = -100000.f;
        tick(1);
        CHECK(level.value("stage_end") == 1.f);
        level.spawnMonster(world, "Crab", 1280.f, 101.f);   // behind the last wall, where it used to stay
        std::optional<EntityHandle> crab = find("Crab");
        CHECK(crab.has_value());
        if (frozen && crab)
            world.getComponent<Velocity>(*crab)->speed = 0.f;
        tick(frozen ? 140 : 60);
        if (frozen)
            CHECK(find("Crab").has_value() && !find("Dobkeratops"));   // still waiting for it
        else
            CHECK(!find("Crab") || world.getComponent<Rigidbody2D>(*find("Crab"))->box.x < 1100.f);
        tick(frozen ? 40 : 200);
        CHECK(!find("Crab") && find("Dobkeratops").has_value());
        for (EntityHandle h : world.getEntitiesWith({typeid(Script)}))
            CHECK(!world.getComponent<Script>(h)->failed);
    }

    // scripts/mob_system.py and enemy_shoot_system.py: the moves and the shots of the "ai" of entities.json.
    {
        Registry world;
        gamelogic level(RTYPE_ENTITIES_FILE, RTYPE_SCENE_FILE);
        GameBindingSystem levelBind(level);
        ScriptSystem scripts(RTYPE_SCRIPTS_DIR);
        auto tick = [&](int n) {
            for (int i = 0; i < n; ++i) {
                levelBind.update(world, kDt);
                scripts.update(world, kDt);
            }
        };
        auto all = [&](const std::string &name) {
            std::vector<EntityHandle> found;
            for (EntityHandle h : world.getEntitiesWith({typeid(Rigidbody2D)}))
                if (level.nameOf(world, h) == name)
                    found.push_back(h);
            return found;
        };
        auto box = [&](EntityHandle h) { return world.getComponent<Rigidbody2D>(h)->box; };

        world.emplaceComponent<Script>(world.createEntity(), "mob_system");
        world.emplaceComponent<Script>(world.createEntity(), "enemy_shoot_system");
        level.addPlayer(world, 0);
        world.getComponent<Rigidbody2D>(*level.player(0))->box.y = 600.f;   // below the monsters

        // An aimed shot (Pod) goes down toward the ship, a straight one (TrashMob) only left.
        const EntityHandle pod = level.spawnEntity(world, "Pod", 900.f, 100.f);
        world.getComponent<Gun>(pod)->cooldown = 0.f;
        tick(1);
        std::vector<EntityHandle> shots = all("EnemyMissile");
        CHECK(shots.size() == 1);
        if (shots.size() == 1) {
            const float x = box(shots[0]).x;
            const float y = box(shots[0]).y;
            tick(2);
            CHECK(box(shots[0]).x < x && box(shots[0]).y > y + 20.f);
        }
        level.destroy(world, pod);
        for (EntityHandle h : all("EnemyMissile"))
            level.destroy(world, h);
        const EntityHandle mob = level.spawnEntity(world, "TrashMob", 900.f, 100.f);
        world.getComponent<Gun>(mob)->cooldown = 0.f;
        tick(1);
        shots = all("EnemyMissile");
        CHECK(shots.size() == 1);
        if (shots.size() == 1) {
            const float y = box(shots[0]).y;
            tick(2);
            CHECK(box(shots[0]).y == y);
        }
        level.destroy(world, mob);
        // A spread (Tank): 3 missiles at once.
        const EntityHandle tank = level.spawnEntity(world, "Tank", 900.f, 300.f);
        const std::size_t before = all("EnemyMissile").size();
        world.getComponent<Gun>(tank)->cooldown = 0.f;
        tick(1);
        CHECK(all("EnemyMissile").size() == before + 3);
        level.destroy(world, tank);

        // A snake: its head brings 6 segments, which follow it and go on once it is killed.
        const EntityHandle head = level.spawnEntity(world, "SnakeHead", 1000.f, 300.f);
        tick(1);
        CHECK(all("SnakeBody").size() == 6);
        tick(10);
        for (EntityHandle segment : all("SnakeBody"))
            CHECK(box(segment).x > box(head).x);
        level.destroy(world, head);
        tick(1);
        const std::vector<EntityHandle> body = all("SnakeBody");
        if (!body.empty()) {
            const float x = box(body[0]).x;
            tick(1);
            CHECK(box(body[0]).x < x);
        }

        // A Walker walks on the floor: the top of a wall of the map, or the bottom of the field.
        const EntityHandle walker = level.spawnEntity(world, "Walker", 1000.f, 100.f);
        tick(1);
        CHECK(box(walker).y + box(walker).h > 360.f && box(walker).y + box(walker).h <= 720.f);

        // A dive (Disc): comes to its stop, waits there, then rushes toward the ship.
        // 120 px/s: at its stop (950) after 13 ticks of 0.1 s, then 0.7 s of wait.
        const EntityHandle disc = level.spawnEntity(world, "Disc", 1100.f, 100.f);
        tick(14);
        const float stop = box(disc).x;
        CHECK(stop <= 950.f && stop > 900.f);
        tick(2);
        CHECK(box(disc).x == stop);
        tick(8);
        CHECK(box(disc).x < stop && box(disc).y > 100.f);

        for (EntityHandle h : world.getEntitiesWith({typeid(Script)}))
            CHECK(!world.getComponent<Script>(h)->failed);
    }

    // The rules of the room (rules.json, game.rule()): their defaults, then the ones a room was opened with.
    {
        gamelogic ruled(RTYPE_ENTITIES_FILE, RTYPE_SCENE_FILE);

        CHECK(ruled.rule("lives") == 3 && ruled.rule("friendly_fire") == 0 && ruled.rule("monster_life") == 100);
        CHECK(!ruled.rule("no_such_rule") && ruled.startLives() == 3);
        ruled.setRoomRules({{"lives", 5}, {"friendly_fire", 1}, {"monster_life", 200}});
        CHECK(ruled.rule("lives") == 5 && ruled.rule("boss_life") == 100 && ruled.startLives() == 5);

        Registry world;
        GameBindingSystem ruledBind(ruled);
        CollisionSystem collisions;
        ScriptSystem logicScripts(RTYPE_SCRIPTS_DIR);
        ScriptSystem physicsScripts(RTYPE_SCRIPTS_DIR, "physics");

        physics::allowCollisions(collisions, ruled.entities());
        ruledBind.setCollisions(collisions);
        world.emplaceComponent<Script>(world.createEntity(), "rules_system");
        world.emplaceComponent<Script>(world.createEntity(), "physics.hit_system", "physics");
        ruled.addPlayer(world, 0);
        ruled.addPlayer(world, 1);
        CHECK(ruled.lives(0) == 5);
        auto tick = [&] {
            ruledBind.update(world, kDt);
            logicScripts.update(world, kDt);
            collisions.update(world, kDt);
            physicsScripts.update(world, kDt);
        };
        // "monster_life" 200%: a Tank (5 HP) comes with 10, once.
        EntityHandle tank = ruled.spawnEntity(world, "Tank", 900.f, 500.f);
        tick();
        tick();
        CHECK(world.getComponent<Life>(tank)->hp == 10);
        // "friendly_fire": the shot of player 0 hurts player 1 (the pair is added by hit_system), never its own ship.
        CHECK(collisions.isAllowed(ruled.layer("missile"), ruled.layer("player")));
        const float shipY = ruled.rules().startY + ruled.rules().startSpacing;
        EntityHandle friendly = ruled.spawnShot(world, 0, "Missile", ruled.rules().startX + 10.f, shipY + 4.f);
        EntityHandle own = ruled.spawnShot(world, 0, "Missile", ruled.rules().startX + 10.f, ruled.rules().startY + 4.f);
        tick();
        CHECK(!world.isAlive(friendly) && world.isAlive(own));
        CHECK(world.getComponent<Life>(*ruled.player(1))->hp == 2 && world.getComponent<Life>(*ruled.player(0))->hp == 3);
        CHECK(ruled.score(0) == 0);
        for (EntityHandle h : world.getEntitiesWith({typeid(Script)}))
            CHECK(!world.getComponent<Script>(h)->failed);
    }

    // entities.json: the layers are names declared at the top, checked when the file is read.
    {
        const std::filesystem::path dir = std::filesystem::temp_directory_path() / "rtype_test_layers";
        std::filesystem::create_directories(dir);
        const std::string path = (dir / "entities.json").string();
        auto write = [&path](const std::string &text) { std::ofstream(path, std::ios::trunc) << text; };
        auto refused = [&path] {
            try {
                gamelogic::loadEntities(path);
            } catch (const std::runtime_error &) {
                return true;
            }
            return false;
        };

        write(R"({"layers": ["wall", "ship"], "collisions": [["ship", "wall"]],
                  "entities": [{"name": "Block", "components": {"Rigidbody2D": {"w": 10, "h": 10, "layer": "wall"}}}]})");
        const Parser entities = gamelogic::loadEntities(path);
        Registry world;
        CHECK(physics::layerIndex(entities, "wall") == 0 && physics::layerIndex(entities, "ship") == 1);
        CollisionSystem pairs;
        physics::allowCollisions(pairs, entities);
        CHECK(pairs.isAllowed(1, 0) && !pairs.isAllowed(0, 0));
        CHECK(world.getComponent<Rigidbody2D>(entities.spawn("Block", world))->layer == 0);
        write(R"({"entities": [{"name": "B", "components": {"Rigidbody2D": {"w": 1, "h": 1, "layer": "wall"}}}]})");
        CHECK(refused());   // no layers, and a body names one
        write(R"({"layers": ["wall", "wall"], "entities": []})");
        CHECK(refused());   // declared twice
        write(R"({"layers": ["wall"], "collisions": [["wall", "lava"]], "entities": []})");
        CHECK(refused());   // unknown layer in a pair
        write(R"({"layers": ["wall"], "entities": [{"name": "B", "components": {"Rigidbody2D": {"w": 1, "h": 1, "layer": "lava"}}}]})");
        CHECK(refused());   // unknown layer of an entity, found before any spawn
        std::filesystem::remove_all(dir);
    }
    return TEST_MAIN_END();
}
