# WaveSystem in Python: sends the monsters by waves, more and faster each time.
# The waves of the level come from its scene file (scenes/level1.json, "waves"):
#   pause                  seconds between two waves
#   first_count            monsters in wave 1, then count_step more per wave (max_count at most)
#   first_interval         seconds between two spawns in wave 1, interval_step faster per wave (min_interval at least)
#   monsters               monsters of entities.json: name, first wave it appears in, how often it is picked
# Read by each room in create(): the module is shared by every room, whatever its level.
# Once the map reached its end (value "stage_end", set by stage_system), no new wave starts: the boss comes.
# The "monster_count" rule of the room (rules.json) changes the monsters of each wave, in percent (at least 1).
import json
import random

import game
import patterns
import rtype
import rules


class WaveSystem:
    def __init__(self, entity):
        self.entity = entity
        with open(game.scene_path()) as scene_file:
            waves = json.load(scene_file)["waves"]
        self.pause = waves["pause"]
        self.first_count = waves["first_count"]
        self.count_step = waves["count_step"]
        self.max_count = waves["max_count"]
        self.first_interval = waves["first_interval"]
        self.interval_step = waves["interval_step"]
        self.min_interval = waves["min_interval"]
        self.monsters = [(m["name"], m["from_wave"], m["weight"]) for m in waves["monsters"]]
        self.walls = patterns.walls()
        self.reset()

    def reset(self):
        self.round = game.round()
        self.wave = 0
        self.to_spawn = 0
        self.interval = 0.0
        self.timer = self.pause

    def start_wave(self):
        self.wave += 1
        count = min(self.max_count, self.first_count + self.count_step * (self.wave - 1))
        self.to_spawn = max(1, round(count * rules.factor("monster_count")))
        self.interval = max(self.min_interval, self.first_interval - self.interval_step * (self.wave - 1))
        self.timer = 0.0
        game.log(f"wave {self.wave} ({self.to_spawn} monsters)")

    def pick_monster(self):
        unlocked = [(name, weight) for name, first, weight in self.monsters if self.wave >= first]
        return random.choices([name for name, _ in unlocked], [weight for _, weight in unlocked])[0]

    def on_update(self, dt):
        if game.round() != self.round:
            self.reset()
        if not game.has_players() or game.is_game_over():
            return
        if self.to_spawn > 0:
            self.timer -= dt
            if self.timer > 0.0:
                return
            name = self.pick_monster()
            width, height = game.entity_size(name)
            # Where the map comes in, out of its walls: a monster in a wall could not be shot.
            game.spawn_monster(name, game.FIELD_WIDTH, patterns.free_height(self.walls, game.FIELD_WIDTH, width, height))
            self.to_spawn -= 1
            self.timer = self.interval
            return
        # Every monster of the wave is out: the pause starts once they are all gone.
        if rtype.moving(game.layer("monster")):
            self.timer = self.pause
            return
        if game.value("stage_end"):
            return
        self.timer -= dt
        if self.timer <= 0.0:
            self.start_wave()


def create(entity):
    return WaveSystem(entity)
