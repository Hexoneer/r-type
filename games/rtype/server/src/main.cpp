/*
** main
** File description:
** main
*/

#include "Exception.hpp"
#include "CommandLine.hpp"
#include "GamePaths.hpp"
#include "Log.hpp"
#include "GameLogic/RoomsSystem.hpp"
#include "admin/AdminConsole.hpp"
#include "network/NetServer.hpp"
#include "ScriptSystem.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
    #include <process.h>
#else
    #include <unistd.h>
#endif

using rtype::server::AdminConsole;
using rtype::server::NetServer;

// The options (-p, --cli, --help): shared/CommandLine.hpp.
static rtype::ServerArguments getOptions(int argc, char **argv)
{
    try {
        return rtype::parseServerArguments(std::vector<std::string>(argv + 1, argv + argc));
    } catch (const rtype::CommandLineError &e) {
        throw ArgumentException(std::string(e.what()) + " (usage: ./r-type_server [-p <port>] [--cli], --help for more)");
    }
}

static void warnNoGui(const std::string &reason)
{
    rtype::server::LogLine(rtype::server::LogLine::Level::Error)
        << "[server] admin panel unavailable (" << reason << "), running in console mode";
}

// games/rtype/utils/server_gui.py: from the repository root, where the binary is; fall back to utils/ of the
// working directory (the game folder).
static std::filesystem::path findGuiScript(const char *argv0)
{
    const std::filesystem::path relative = std::filesystem::path("games") / "rtype" / "utils" / "server_gui.py";
    std::error_code ec;
    std::filesystem::path exe = std::filesystem::canonical(argv0, ec);

    if (!ec && std::filesystem::exists(exe.parent_path() / relative))
        return exe.parent_path() / relative;
    if (std::filesystem::exists("utils/server_gui.py"))
        return std::filesystem::absolute("utils/server_gui.py");
    return {};
}

#ifdef _WIN32
static std::string quote(const std::string &arg)
{
    return "\"" + arg + "\"";
}
#endif

// Hands over to the Python admin panel, which starts the server itself with --cli.
// Returns false (and the caller runs the server in the console) when the panel cannot be started.
static bool launchGui(const char *argv0, uint16_t port, int &exitCode)
{
#ifndef _WIN32
    if (!std::getenv("DISPLAY") && !std::getenv("WAYLAND_DISPLAY")) {
        warnNoGui("no display");
        return false;
    }
#endif
    std::filesystem::path script = findGuiScript(argv0);
    if (script.empty()) {
        warnNoGui("games/rtype/utils/server_gui.py not found");
        return false;
    }
    std::error_code ec;
    std::filesystem::path self = std::filesystem::canonical(argv0, ec);
    std::string server = ec ? std::string(argv0) : self.string();
    std::string scriptStr = script.string();
    std::string portStr = std::to_string(port);
#ifdef _WIN32
    const char *python = "python";
    scriptStr = quote(scriptStr);
    server = quote(server);
#else
    const char *python = "python3";
#endif
    std::vector<const char *> args = {python, scriptStr.c_str(), "--server", server.c_str(),
        "--port", portStr.c_str(), "--autostart", nullptr};

#ifdef _WIN32
    intptr_t code = _spawnvp(_P_WAIT, python, args.data());
    if (code != -1) {
        exitCode = static_cast<int>(code);
        return true;
    }
#else
    (void)exitCode;
    execvp(python, const_cast<char *const *>(args.data()));
#endif
    warnNoGui(std::string("cannot run ") + python + ": " + std::strerror(errno));
    return false;
}

static void run(uint16_t port)
{
#ifdef RTYPE_SCRIPTING
    // The GIL needs a warmup or else it shits itself when a script is loaded for the first time.
    // Jveu me pendre hein le bug le plus chelou a trouver de ma vie - Hugo
    ScriptSystem warmup("scripts");
#endif
    NetServer server(port);
    RoomsSystem rooms(server, port);
    AdminConsole console(server, rooms);

    console.start();
    rooms.run();
}

int main(int argc, char **argv)
{
    try {
        // The path of the binary is made absolute before the move into the game folder.
        std::error_code ec;
        const std::string self = std::filesystem::canonical(argv[0], ec).string();

        if (!ec)
            argv[0] = const_cast<char *>(self.c_str());
        rtype::enterGameDir(argv[0]);
        const rtype::ServerArguments options = getOptions(argc, argv);

        if (options.help) {
            std::cout << rtype::SERVER_USAGE << std::endl;
            return 0;
        }
        int exitCode = 0;

        if (options.gui && launchGui(argv[0], options.port, exitCode))
            return exitCode;
        run(options.port);
    } catch (const std::exception &e) {
        rtype::server::LogLine(rtype::server::LogLine::Level::Error) << "Error: " << e.what();
        return 84;
    }
    return 0;
}
