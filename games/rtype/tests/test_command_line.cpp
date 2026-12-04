/*
** R-Type
** File description:
** test_command_line
*/

// The command lines of r-type_server and r-type_client (shared/CommandLine.hpp).
#include "CommandLine.hpp"
#include "TestUtils.hpp"

using namespace rtype;

template <typename Parse>
static bool refused(Parse parse, const std::vector<std::string> &args)
{
    try {
        parse(args);
    } catch (const CommandLineError &) {
        return true;
    }
    return false;
}

static void testPort()
{
    CHECK(parsePort("1") == 1 && parsePort("4242") == 4242 && parsePort("65535") == 65535);
    for (const char *bad : {"", "0", "65536", "-1", "42a", " 42", "abc", "4242 "}) {
        bool threw = false;
        try { parsePort(bad); } catch (const CommandLineError &) { threw = true; }
        CHECK(threw);
    }
}

static void testServer()
{
    ServerArguments a = parseServerArguments({});
    CHECK(a.port == DEFAULT_PORT && a.gui && !a.help);
    a = parseServerArguments({"-p", "4141", "--cli"});
    CHECK(a.port == 4141 && !a.gui);
    a = parseServerArguments({"--nogui", "4141"});   // the old form, still used by scripts
    CHECK(a.port == 4141 && !a.gui);
    CHECK(parseServerArguments({"--help"}).help);
    CHECK(refused(parseServerArguments, {"-p"}));               // no value
    CHECK(refused(parseServerArguments, {"-p", "abc"}));
    CHECK(refused(parseServerArguments, {"-p", "4141", "4242"})); // the port twice
    CHECK(refused(parseServerArguments, {"-h"}));               // -h is the host of the client
    CHECK(refused(parseServerArguments, {"--port=4141"}));
}

static void testClient()
{
    ClientArguments a = parseClientArguments({});
    CHECK(a.host == DEFAULT_HOST && a.port == DEFAULT_PORT && !a.help);
    a = parseClientArguments({"-p", "4141", "-h", "10.0.0.2"});   // any order
    CHECK(a.host == "10.0.0.2" && a.port == 4141);
    a = parseClientArguments({"-p", "4141"});
    CHECK(a.host == DEFAULT_HOST && a.port == 4141);
    a = parseClientArguments({"10.0.0.2", "4141"});   // the old form
    CHECK(a.host == "10.0.0.2" && a.port == 4141);
    a = parseClientArguments({"-h", "server.local", "4141"});
    CHECK(a.host == "server.local" && a.port == 4141);
    CHECK(parseClientArguments({"--help"}).help);
    CHECK(refused(parseClientArguments, {"-h"}));
    CHECK(refused(parseClientArguments, {"-p", "0"}));
    CHECK(refused(parseClientArguments, {"-x"}));
    CHECK(refused(parseClientArguments, {"-h", "a", "-h", "b"}));
    CHECK(refused(parseClientArguments, {"a", "4141", "4242"}));
}

int main()
{
    testPort();
    testServer();
    testClient();
    return TEST_MAIN_END();
}
