/*
** R-Type
** File description:
** GamePaths
*/

#pragma once

#include <cstdlib>
#include <filesystem>
#include <vector>

namespace rtype {
    /// Python scripts of the game (server rules, and client/ for the client console), relative to the game folder.
    inline constexpr const char *SCRIPTS_DIR = "scripts";

    /**
     * @brief Moves the process into the folder of the game (games/rtype), where assets/, scenes/, ui/, scripts/,
     * entities.json, game.json and visuals.json are read from by relative paths.
     *
     * Nothing is done when the working directory already is a game folder (it has an entities.json: a launch from
     * games/rtype, or an installed game). Otherwise the folder is the first one that has an entities.json among: the
     * environment variable RTYPE_DIR, the folder of the binary (an installed game launched from elsewhere), and the
     * game folder of the source tree the binary was built from (RTYPE_GAME_DIR, defined by CMake).
     *
     * @param binary Path of the running binary (argv[0]), to find its folder; nullptr to skip it.
     */
    inline void enterGameDir(const char *binary = nullptr)
    {
        namespace fs = std::filesystem;
        std::error_code ec;

        if (fs::is_regular_file("entities.json", ec))
            return;
        std::vector<fs::path> candidates;

        if (const char *env = std::getenv("RTYPE_DIR"))
            candidates.emplace_back(env);
        if (binary && *binary) {
            const fs::path self = fs::absolute(binary, ec);

            if (!ec)
                candidates.push_back(self.parent_path());
        }
#ifdef RTYPE_GAME_DIR
        candidates.emplace_back(RTYPE_GAME_DIR);
#endif
        for (const fs::path &dir : candidates) {
            if (!dir.empty() && fs::is_regular_file(dir / "entities.json", ec)) {
                fs::current_path(dir, ec);
                return;
            }
        }
    }
}
