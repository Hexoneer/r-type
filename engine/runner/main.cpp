/*
** Engine
** File description:
** main
*/

// engine-run: runs a game that is only JSON and Python (see GameRunner.hpp).
//   engine-run <game folder> [--headless] [--frames N]

#include <cstdlib>
#include <iostream>
#include <string>
#include "GameRunner.hpp"

int main(int argc, char **argv)
{
    runtime::Options options;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (arg == "--headless")
            options.headless = true;
        else if (arg == "--frames" && i + 1 < argc)
            options.maxFrames = std::atol(argv[++i]);
        else if (!arg.empty() && arg[0] != '-' && options.gameDir.empty())
            options.gameDir = arg;
        else {
            std::cerr << "usage: " << argv[0] << " <game folder> [--headless] [--frames N]" << std::endl;
            return 84;
        }
    }
    if (options.gameDir.empty()) {
        std::cerr << "usage: " << argv[0] << " <game folder> [--headless] [--frames N]" << std::endl;
        return 84;
    }
    return runtime::run(options);
}
