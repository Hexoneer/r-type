/*
** Engine
** File description:
** test_physics_components
*/

// The physics components in JSON: Rigidbody2D with a named layer and hitboxes, the layers and the collisions of a
// file, and the errors found when it is loaded.

#include "CollisionSystem.hpp"
#include "Parser.hpp"
#include "PhysicsComponents.hpp"
#include "Rigidbody2D.hpp"
#include "TestUtils.hpp"

#include <fstream>
#include <filesystem>

static bool refused(const std::string &text)
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "engine_test_physics.json";

    std::ofstream(path, std::ios::trunc) << text;
    Parser parser;
    try {
        physics::loadEntities(parser, path.string());
    } catch (const std::runtime_error &) {
        return true;
    }
    return false;
}

int main()
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "engine_test_physics_ok.json";

    std::ofstream(path, std::ios::trunc) << R"({
        "layers": ["wall", "ship"], "collisions": [["ship", "wall"]],
        "entities": [
          {"name": "Block", "components": {"Rigidbody2D": {"w": 10, "h": 10, "layer": "wall"}, "Velocity": {"speed": 5}}},
          {"name": "C", "components": {"Rigidbody2D": {"w": 100, "h": 100, "layer": "ship",
             "hitboxes": [{"x": 0, "y": 0, "w": 100, "h": 20}, {"x": 80, "y": 0, "w": 20, "h": 100}]}}}
        ]})";
    Parser parser;
    physics::loadEntities(parser, path.string());
    Registry world;
    CHECK(physics::layerIndex(parser, "wall") == 0 && physics::layerIndex(parser, "ship") == 1);
    CollisionSystem collisions;
    physics::allowCollisions(collisions, parser);
    CHECK(collisions.isAllowed(1, 0) && !collisions.isAllowed(0, 0));
    const Rigidbody2D *block = world.getComponent<Rigidbody2D>(parser.spawn("Block", world));
    CHECK(block && block->layer == 0 && block->box.w == 10 && block->parts.empty());
    const Rigidbody2D *shape = world.getComponent<Rigidbody2D>(parser.spawn("C", world));
    CHECK(shape && shape->layer == 1 && shape->parts.size() == 2);

    CHECK(refused(R"({"entities": [{"name": "B", "components": {"Rigidbody2D": {"w": 1, "h": 1, "layer": "wall"}}}]})"));   // no layers
    CHECK(refused(R"({"layers": ["a", "a"], "entities": []})"));                                                              // declared twice
    CHECK(refused(R"({"layers": ["a"], "collisions": [["a", "b"]], "entities": []})"));                                       // unknown in a pair
    CHECK(refused(R"({"layers": ["a"], "entities": [{"name": "B", "components": {"Rigidbody2D": {"w": 1, "h": 1, "layer": "b"}}}]})"));
    CHECK(refused(R"({"layers": ["a"], "entities": [{"name": "B", "components": {"Rigidbody2D": {"w": 10, "h": 10, "layer": "a",
        "hitboxes": [{"x": 5, "y": 0, "w": 10, "h": 5}]}}}]})"));   // a hitbox outside its box
    std::filesystem::remove(path);
    return TEST_MAIN_END();
}
