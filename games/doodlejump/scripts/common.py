# Helpers shared by the systems of the game. The state of the game is not here: it is the GameState component
# of the "Game" entity (and the other settings are the Config components of entities.json), so a script only
# reads and writes components.
import json

import ecs


def config(name):
    """The first component called `name` of the world (a settings component, alone in the game), or None."""
    for thing in ecs.query(name):
        return ecs.get(thing, name)
    return None


def game():
    """The GameState: phase ("title", "playing", "dead"), score, best score."""
    return config("GameState")


def playing():
    state = game()
    return state is not None and state.phase == "playing"


def start(state):
    state.phase = "playing"
    state.score = 0.0


def die(state):
    """The player is dead: the score is kept if it is the best."""
    if state.phase != "playing":
        return
    state.phase = "dead"
    if int(state.score) > state.best:
        state.best = int(state.score)
        try:
            with open(state.best_file, "w") as file:
                json.dump({"best": state.best}, file)
        except OSError:
            pass   # not saved: the game goes on
