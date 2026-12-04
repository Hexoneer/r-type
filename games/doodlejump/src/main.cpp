/*
** Doodle Jump
** File description:
** main
*/

// The whole game is data: game.json, entities.json and the Python systems of scripts/. The engine runs it.
#include "GameRunner.hpp"

int main(int argc, char **argv)
{
    return runtime::run({argc > 1 ? argv[1] : DOODLE_GAME_DIR});
}
