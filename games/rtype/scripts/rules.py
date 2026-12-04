# The rules a room was opened with (rules.json), for the systems: game.rule(name), with a fallback when a game
# designer removed the rule from rules.json.
import game


def get(name, default):
    """The value of a rule of the room, `default` if rules.json has no such rule."""
    try:
        return game.rule(name)
    except KeyError:
        return default


def factor(name):
    """A rule in percent ("monster_life": 150) as a factor (1.5); 1.0 without the rule."""
    return get(name, 100) / 100.0
