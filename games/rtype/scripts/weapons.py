# Weapons and bonuses of the players, used by shoot_system, missile_system, hit_system and bonus_system.
#
# Data only (as patterns.py, the module is shared by every room):
#  - entities.json: what an item gives ("bonus"), how a shot flies ("shot"), how often a monster drops an
#    item ("drop", 0 to 1, else game.json "bonus.drop_chance");
#  - game.json: the lasers and their levels ("weapons"), the items dropped and the limits ("bonus").
#
# What a player has is kept in values of its room, so every system sees it. They are named "player<p>.",
# which a new level keeps and a new game clears (gamelogic); the death of the ship clears them too
# (bonus_system), as in R-Type:
#   player<p>.force   1 once the player has the Force (given by its first crystal)
#   player<p>.laser   0: no laser, n: the n-th laser of game.json "weapons.lasers"
#   player<p>.level   level of the laser: 1, one more for each crystal of the same color
#   player<p>.bits    number of Bits, 0 to "max_bits"
#   player<p>.speed   number of speed-ups, 0 to "max_speed"
import json
import os
import random

import game
import rtype
import rules

STATE = ("force", "laser", "level", "bits", "speed")
POD_GAP = 4.0   # between the ship and its Force or Bits

_files = {}
_entities = None


def _load(name):
    """A json file of the game folder (read once: the same for every room)."""
    if name not in _files:
        root = os.path.dirname(os.path.dirname(os.path.abspath(game.scene_path())))
        with open(os.path.join(root, name)) as json_file:
            _files[name] = json.load(json_file)
    return _files[name]


def entity(name):
    """The entry of entities.json of that name, {} if there is none."""
    global _entities
    if _entities is None:
        _entities = {e["name"]: e for e in _load("entities.json")["entities"]}
    return _entities.get(name, {})


def player_entity():
    """The entity of the ships (game.json "player.entity")."""
    return _load("game.json").get("player", {}).get("entity", "Player")


def config():
    """The "weapons" and "bonus" parts of game.json."""
    rules = _load("game.json")
    return rules.get("weapons", {}), rules.get("bonus", {})


def lasers():
    """Names of the lasers, in the order of game.json (laser n is lasers()[n - 1])."""
    return list(config()[0].get("lasers", {}))


def get(pid, key):
    return int(game.value(f"player{pid}.{key}"))


def put(pid, key, value):
    game.set_value(f"player{pid}.{key}", float(value))


def has_anything(pid):
    return any(get(pid, key) for key in STATE)


def reset(pid):
    for key in STATE:
        put(pid, key, 0)


def pod_box(ship, name, index):
    """(x, y, w, h) of a pod of a ship (its body): the Force (index 0) in front of it, the Bits above
    (index 0) and below (index 1) it."""
    w, h = game.entity_size(name)
    if name == "Force":
        return ship.x + ship.w + POD_GAP, ship.y + ship.h / 2.0 - h / 2.0, w, h
    x = ship.x + ship.w / 2.0 - w / 2.0
    return (x, ship.y - h - POD_GAP, w, h) if index == 0 else (x, ship.y + ship.h + POD_GAP, w, h)


def fire_plan(pid):
    """(cooldown, names of the shots) of the weapon of the player. Without a laser: the missile."""
    weapons, _ = config()
    laser = get(pid, "laser")
    names = lasers()

    if laser < 1 or laser > len(names):
        return weapons.get("shot", {}).get("cooldown", 0.25), [None]
    levels = weapons["lasers"][names[laser - 1]]["levels"]
    step = levels[min(max(get(pid, "level"), 1), len(levels)) - 1]
    return step["cooldown"], step["shots"]


def pickup(pid, item):
    """The player touched an item: gives what its "bonus" says (the effect shows on the ship)."""
    weapons, bonus = config()
    gives = entity(item).get("bonus", {})

    if "laser" in gives and gives["laser"] in lasers():
        laser = lasers().index(gives["laser"]) + 1
        levels = len(weapons["lasers"][gives["laser"]]["levels"])
        if not get(pid, "force"):
            # The first crystal brings the Force, with the laser of its color.
            put(pid, "force", 1)
            put(pid, "laser", laser)
            put(pid, "level", 1)
        elif get(pid, "laser") == laser:
            put(pid, "level", min(get(pid, "level") + 1, levels))
        else:
            # Another color: another laser, at the same level (never a step back).
            put(pid, "laser", laser)
    if "bit" in gives:
        put(pid, "bits", min(get(pid, "bits") + int(gives["bit"]), int(bonus.get("max_bits", 2))))
    if "speed" in gives:
        put(pid, "speed", min(get(pid, "speed") + int(gives["speed"]), int(bonus.get("max_speed", 2))))


def drop(target):
    """A monster killed by a player: maybe leaves an item where it was. Never a boss. The "bonus_drops" rule of the
    room (rules.json) multiplies the chance (0%: no item)."""
    _, bonus = config()
    info = entity(game.entity_name(target))
    items = bonus.get("items", {})
    chance = info.get("drop", bonus.get("drop_chance", 0.0)) * rules.factor("bonus_drops")

    if info.get("boss") or not items or random.random() >= chance:
        return
    item = random.choices(list(items), weights=list(items.values()))[0]
    body = rtype.get_body(target)
    w, h = game.entity_size(item)
    game.spawn(item, body.x + body.w / 2.0 - w / 2.0, body.y + body.h / 2.0 - h / 2.0)


def damage(target, amount, attacker=None):
    """Removes HP from an entity and destroys it if it has none left. `attacker` (a player id) gets
    the Reward of the target when it dies, and maybe an item (drop)."""
    life = rtype.get_life(target)
    player = game.player_of(target)

    if life is not None:
        if life.invincible > 0.0:
            return
        life.hp -= amount
        if life.hp > 0:
            if player is not None:
                life.invincible = game.INVINCIBILITY
            return
    if player is not None:
        game.kill_player(player)
        game.log(f"player {player} died, {game.lives(player)} lives left")
        return
    reward = rtype.get_reward(target)
    if reward is not None and attacker is not None:
        game.add_score(attacker, reward.points)
        drop(target)
    game.destroy(target)
