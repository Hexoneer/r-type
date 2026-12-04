/*
** R-Type
** File description:
** test_console
*/

#include "console/DevConsole.hpp"
#include "ecs/Registry.hpp"
#include "TestUtils.hpp"
#include <optional>
#include <string>
#include <vector>

// DevConsole of the engine, without its terminal thread: commands, arguments, guard, help.

static void testCommands()
{
    DevConsole console;
    Registry registry;
    std::vector<std::string> received;

    console.add("say", "<text>", "print a text", [&](Registry &, const std::string &args) {
        received.push_back(args);
        console.print("said " + args);
    });
    console.execute(registry, "  say   hello world  ");
    CHECK((received == std::vector<std::string>{"hello world"}));   // the rest of the line, trimmed
    console.execute(registry, "say");
    CHECK(received.back().empty());
    console.execute(registry, "   ");   // an empty line does nothing
    CHECK(received.size() == 2);

    // run(): what the command printed, for a chat box.
    CHECK((console.run(registry, "say hi") == std::vector<std::string>{"said hi"}));
    CHECK((console.run(registry, "nope") == std::vector<std::string>{"unknown command 'nope', type 'help'"}));
}

static void testGuardAndHelp()
{
    DevConsole console;
    Registry registry;
    bool admin = false;
    int ran = 0;

    console.add("kill", "", "admin only", [&](Registry &, const std::string &) { ++ran; });
    console.add("ping", "", "for everyone", [&](Registry &, const std::string &) { ++ran; });
    console.setGuard([&](const std::string &command) -> std::optional<std::string> {
        if (command == "kill" && !admin)
            return "refused";
        return std::nullopt;
    });
    CHECK((console.run(registry, "kill") == std::vector<std::string>{"refused"}));
    CHECK(ran == 0);
    console.execute(registry, "ping");
    CHECK(ran == 1);
    admin = true;
    console.execute(registry, "kill");
    CHECK(ran == 2);

    console.addHelpNote("a note");
    // "help" is never guarded: a title, itself, each command, then the notes.
    const std::vector<std::string> help = console.run(registry, "help");
    CHECK(help.size() == 5);
    CHECK(help.back() == "a note");
    CHECK(help[2].find("kill") != std::string::npos && help[2].find("admin only") != std::string::npos);
    CHECK(DevConsole::trim(" \t a b \r\n") == "a b");
}

int main()
{
    testCommands();
    testGuardAndHelp();
    return TEST_MAIN_END();
}
