# BossSystem in Python: the boss of the level, once its map reached the end.
# The "boss" of the level scene names a boss of entities.json ("boss": true: a ship touching it does
# not destroy it) and how it moves and calls help:
#   "boss": { "entity": "Dobkeratops", "x": 820, "y": 60,
#             "amplitude": 50, "speed": 0.8, "minions": "Insect", "minion_every": 4.0 }
#  - when stage_system set "stage_end" and the last monsters are gone, the boss comes at (x, y): by
#    default at the right of the field, centered (its life bar tells the players); monsters still there
#    LEFTOVER_TIME seconds after the end of the map are destroyed, so that nothing can hold the boss back;
#  - it moves up and down around that height (amplitude in pixels, speed in radians/s), shoots with
#    its Gun (enemy_shoot_system) and, with "minions", sends that monster every minion_every seconds;
#  - its life goes to the clients (game.set_boss_life), which show a bar at the bottom of the screen;
#  - beaten: CLEAR_DELAY seconds later, game.level_done(): the room goes on with the next level, lives and
#    scores kept (after the last one the game is won). A new game (game over) starts from the beginning.
# Any boss of entities.json can also be called at once, wherever the map is (the "boss <name>" cheat, to try a
# boss that no level uses yet): the value "boss_summon" is its number in patterns.bosses(), plus 1. It comes
# centered on the right of the field, with the moves of the level; beaten, the level goes on as before.
# The boss entry of entities.json can split the fight in phases, by the life left (docs/entities.md):
#   "ai": { "phases": [
#       { "from": 100, "shot": { "pattern": "aimed" } },
#       { "from": 60, "shot": { "pattern": "spread", "count": 5, "angle": 50 }, "cooldown": [0.5, 0.9],
#         "amplitude": 120, "speed": 1.2, "enter_shot": { "pattern": "ring", "count": 16 }, "invincible": 1.0 },
#       { "from": 25, "dash": { "every": 5.0, "distance": 450, "speed": 900 }, "minions": "Insect" } ] }
#  - a phase starts once the life of the boss is at or below "from" percent (the first one: from the start);
#  - its keys replace those of the level scene for that phase (amplitude, speed, minions, minion_every), its
#    "shot" the one the boss fires (enemy_shoot_system), its "cooldown" the delay of its Gun;
#  - when it starts: its "enter_shot" is fired once, and the boss ignores damage "invincible" seconds;
#  - "dash": every "every" seconds the boss charges "distance" pixels to the left at "speed", then comes back.
import json
import math
import random

import engine
import game
import patterns
import rtype
import rules

ARRIVAL_DELAY = 2.0   # seconds between the last monster gone and the boss
CLEAR_DELAY = 5.0     # seconds between the boss beaten and the next level
LEFTOVER_TIME = 15.0  # seconds after the end of the map before the monsters left are destroyed
MARGIN = 40.0         # pixels between the boss and the right of the field


class BossSystem:
    def __init__(self, entity):
        self.entity = entity
        with open(game.scene_path()) as scene_file:
            self.config = json.load(scene_file).get("boss")
        self.walls = patterns.walls()
        self.reset()

    def reset(self):
        game.set_boss_life(0)
        self.round = game.round()
        self.boss = None
        self.hp_max = 1
        self.delay = ARRIVAL_DELAY
        self.summoned = False
        self.leftover = LEFTOVER_TIME
        self.clear_timer = 0.0
        self.phase = 0.0
        self.base_x = 0.0
        self.base_y = 0.0
        self.phases = []
        self.current = -1         # index in self.phases, -1 before the boss
        self.dash_timer = 0.0
        self.dash = None          # [direction (1: going left, -1: coming back), offset in pixels]
        game.set_value("boss_phase", 0.0)
        game.set_value("boss_phase_shot", 0.0)
        self.minion_timer = self.config.get("minion_every", 0.0) if self.config else 0.0

    def arrive(self, summoned=None):
        name = summoned or self.config["entity"]
        width, height = game.entity_size(name)
        # The place of the level is the one of its boss: another one comes centered on the right.
        place = self.config if summoned is None else {}
        y = place.get("y", (game.FIELD_HEIGHT - height) / 2.0)
        x = place.get("x", game.FIELD_WIDTH - width - MARGIN)
        self.summoned = summoned is not None
        self.boss = game.spawn(name, x, y)
        self.base_x = x
        self.base_y = y
        life = rtype.get_life(self.boss)
        # The "boss_life" rule of the room (rules.json), before the bar counts from it.
        life.hp = max(1, round(life.hp * rules.factor("boss_life")))
        self.hp_max = max(1, life.hp)
        self.phases = sorted(patterns.ai_of(name).get("phases", []), key=lambda phase: -phase.get("from", 100))
        game.log(f"boss {name} ({self.hp_max} HP, {max(1, len(self.phases))} phase(s))")

    def param(self, key, default):
        """A key of the current phase, else of the level scene, else the default."""
        if 0 <= self.current < len(self.phases) and key in self.phases[self.current]:
            return self.phases[self.current][key]
        return self.config.get(key, default)

    def update_phase(self, percent):
        current = 0
        for i, phase in enumerate(self.phases):
            if percent <= phase.get("from", 100):
                current = i
        if current == self.current:
            return
        first = self.current < 0
        self.current = current
        game.set_value("boss_phase", float(current))
        if not self.phases:
            return
        phase = self.phases[current]
        cooldown = phase.get("cooldown")
        gun = rtype.get_gun(self.boss)
        if cooldown and gun is not None:
            gun.min, gun.max = float(cooldown[0]), float(cooldown[1])
            gun.cooldown = min(gun.cooldown, gun.max)
        self.dash_timer = phase.get("dash", {}).get("every", 0.0)
        if first:
            return
        game.log(f"boss phase {current + 1}/{len(self.phases)}")
        if "enter_shot" in phase:
            game.set_value("boss_phase_shot", 1.0)
        if phase.get("invincible", 0.0) > 0.0:
            rtype.get_life(self.boss).invincible = float(phase["invincible"])

    def move_dash(self, body, dt):
        dash = self.param("dash", None)
        if not dash:
            body.x = self.base_x
            return
        if self.dash is None:
            self.dash_timer -= dt
            if self.dash_timer <= 0.0:
                self.dash = [1.0, 0.0]
        else:
            self.dash[1] += self.dash[0] * dash.get("speed", 900.0) * dt
            if self.dash[1] >= dash.get("distance", 400.0):
                self.dash[0] = -1.0
            elif self.dash[1] <= 0.0:
                self.dash = None
                self.dash_timer = dash.get("every", 5.0)
        body.x = self.base_x - (self.dash[1] if self.dash else 0.0)

    def fight(self, dt):
        body = rtype.get_body(self.boss)
        percent = max(1, math.ceil(100 * rtype.get_life(self.boss).hp / self.hp_max))
        self.update_phase(percent)
        self.phase += self.param("speed", 0.8) * dt
        y = self.base_y + self.param("amplitude", 0.0) * math.sin(self.phase)
        body.y = min(max(y, 0.0), game.FIELD_HEIGHT - body.h)
        self.move_dash(body, dt)
        game.set_boss_life(percent)
        minion = self.param("minions", None)
        if minion:
            self.minion_timer -= dt
            if self.minion_timer <= 0.0:
                self.minion_timer = self.param("minion_every", 4.0)
                width, height = game.entity_size(minion)
                game.spawn_monster(minion, game.FIELD_WIDTH, patterns.free_height(self.walls, game.FIELD_WIDTH, width, height))

    def on_update(self, dt):
        if game.round() != self.round:
            self.reset()
        if self.config is None or not game.has_players() or game.is_game_over():
            return
        if self.clear_timer > 0.0:
            self.clear_timer -= dt
            if self.clear_timer <= 0.0:
                game.level_done()
                self.reset()
            return
        summon = int(game.value("boss_summon"))
        if summon:
            game.set_value("boss_summon", 0.0)
            names = patterns.bosses()
            if self.boss is None and 0 < summon <= len(names):
                self.arrive(names[summon - 1])
                return
        if self.boss is None:
            # The end of the map, and the last wave gone.
            if not game.value("stage_end"):
                return
            monsters = rtype.moving(game.layer("monster"))
            if monsters:
                self.leftover -= dt
                if self.leftover > 0.0:
                    return
                game.log(f"{len(monsters)} monster(s) left at the end of the map: destroyed for the boss")
                for h in monsters:
                    game.destroy(h)
                return
            self.delay -= dt
            if self.delay <= 0.0:
                self.arrive()
            return
        if not engine.is_alive(self.boss):
            game.set_boss_life(0)
            game.log("boss beaten")
            self.boss = None
            if self.summoned:
                # Called by a cheat: the level goes on, its own boss still to come.
                self.reset()
                return
            self.clear_timer = CLEAR_DELAY
            return
        self.fight(dt)


def create(entity):
    return BossSystem(entity)
