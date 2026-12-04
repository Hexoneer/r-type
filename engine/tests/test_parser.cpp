/*
** R-Type
** File description:
** test_parser
*/

#include "Parser.hpp"
#include "TestUtils.hpp"
#include <stdexcept>

class Hp : public IComponents {
public:
    explicit Hp(int hp) : hp(hp) {}
    int hp;
};

template <class F>
static bool throws(F&& fn)
{
    try { fn(); } catch (const std::runtime_error&) { return true; }
    return false;
}

int main()
{
    Parser parser;
    Registry registry;

    parser.registerComponent("Hp", [](Registry& r, EntityHandle h, const nlohmann::json& j) {
        r.emplaceComponent<Hp>(h, j.value("hp", 1));
    });
    parser.loadString(R"({"entities":[
        {"name":"mob","components":{"Hp":{"hp":3}}},
        {"name":"empty"}]})");
    CHECK(parser.has("mob") && parser.has("empty") && !parser.has("nope"));
    CHECK(parser.names() == (std::vector<std::string>{"mob", "empty"}));   // file order
    CHECK(parser.index("mob") == 0 && parser.index("empty") == 1);

    EntityHandle mob = parser.spawn("mob", registry);
    CHECK(registry.getComponent<Hp>(mob) && registry.getComponent<Hp>(mob)->hp == 3);
    CHECK(registry.isAlive(parser.spawn("empty", registry)));
    CHECK(throws([&] { parser.spawn("nope", registry); }));

    // erreurs : rien n'est chargé et rien ne fuit
    CHECK(throws([&] { parser.loadString("{oops"); }));
    CHECK(throws([&] { parser.loadString(R"({"foo":1})"); }));
    CHECK(throws([&] { parser.loadString(R"({"entities":[{"components":{}}]})"); }));
    CHECK(throws([&] { parser.loadString(R"({"entities":[{"name":"a","components":{"Hp":{}}},{"name":"b","components":{"Ghost":{}}}]})"); }));
    CHECK(!parser.has("a"));
    CHECK(throws([&] { parser.index("a"); }));
    // a later file: new names after the others, a reloaded name keeps its place
    parser.loadString(R"({"entities":[{"name":"boss"},{"name":"mob","components":{"Hp":{"hp":9}}}]})");
    CHECK(parser.names() == (std::vector<std::string>{"mob", "empty", "boss"}));
    CHECK(parser.index("boss") == 2 && parser.index("mob") == 0);
    CHECK(throws([&] { parser.load("/does/not/exist.json"); }));

    // un builder qui échoue détruit l'entité à moitié construite
    parser.registerComponent("Bad", [](Registry&, EntityHandle, const nlohmann::json& j) { j.at("missing"); });
    parser.loadString(R"({"entities":[{"name":"bad","components":{"Bad":{}}}]})");
    size_t before = registry.entityCount();
    try { parser.spawn("bad", registry); } catch (const std::exception&) {}
    CHECK(registry.entityCount() == before);
    return TEST_MAIN_END();
}
