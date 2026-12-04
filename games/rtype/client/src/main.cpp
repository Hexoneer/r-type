/*
** main
** File description:
** main
*/

#include "Core/Core.hpp"
#include "CommandLine.hpp"
#include "GamePaths.hpp"
#include "ScriptSystem.hpp"
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char **argv)
{
    rtype::ClientArguments options;

    // The options (-h, -p, --help): shared/CommandLine.hpp.
    try {
        options = rtype::parseClientArguments(std::vector<std::string>(argv + 1, argv + argc));
    } catch (const rtype::CommandLineError &e) {
        std::cerr << "Error: " << e.what() << "\n" << rtype::CLIENT_USAGE << std::endl;
        return 84;
    }
    if (options.help) {
        std::cout << rtype::CLIENT_USAGE << std::endl;
        return 0;
    }
    try {
        rtype::enterGameDir(argv[0]);   // assets/, ui/, scenes/ and the json files are read from games/rtype
#ifdef RTYPE_SCRIPTING
        // Same as the server's main : GIL needs a warmup
        ScriptSystem warmup("scripts/client");
#endif
        Core core(options.host, options.port);

        core.run();
    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 84;
    }
    return 0;
}
