# StageSystem in Python: the map of the level scrolls behind the game, and its walls stop the ships
# and the shots. The "stage" of the level scene names an entity of entities.json (its sprite is the
# map, its layer "decor" collides with nothing), the scrolling speed in pixels per second, the walls
# of the map (made by utils/stage_walls.py, in map pixels) and how much the map is enlarged:
#   "stage": { "entity": "Stage1", "speed": 90, "walls": "scenes/walls/rtype-stage1.json", "scale": 3,
#              "start": 0 }
# The map starts with its left side at "start" (default 0: the left of the field; FIELD_WIDTH: it
# comes in from the right, for a map with walls where the ships appear) and goes left until its last
# screen, which stays.
# A new game (the world cleared) starts it again from the beginning. Values of the room for the other
# scripts:
#   stage_end   1 once the map reached its last screen (no more waves, the boss comes), 0 before.
#   map_x       x of the left of the map in the field: where its walls are (the monsters walking on them).
#  - a ship touching a wall loses a life, unless it is invincible (hit or respawn just before);
#  - a shot, of a player or of a monster, touching a wall is destroyed;
#  - the monsters fly through the walls.
import bisect
import json
import os

import engine
import game
import rtype


class StageSystem:
    def __init__(self, entity):
        self.entity = entity
        with open(game.scene_path()) as scene_file:
            self.stage = json.load(scene_file).get("stage")
        self.map = None
        self.walls = []    # (x, y, w, h) in field pixels, the map at x = 0, sorted by x
        self.lefts = []    # x of each wall, for bisect
        self.widest = 0.0
        if self.stage is not None and "walls" in self.stage:
            scale = self.stage.get("scale", 3)
            # Relative to the repository root, the folder above scenes/: found from any launch folder.
            root = os.path.dirname(os.path.dirname(os.path.abspath(game.scene_path())))
            with open(os.path.join(root, self.stage["walls"])) as walls_file:
                rects = json.load(walls_file)["rects"]
            self.walls = sorted((x * scale, y * scale, w * scale, h * scale) for x, y, w, h in rects)
            self.lefts = [wall[0] for wall in self.walls]
            self.widest = max((wall[2] for wall in self.walls), default=0.0)

    def touches_wall(self, body, map_x):
        """Whether a body overlaps a wall of the map drawn at map_x."""
        left = body.x - map_x
        # Only the walls starting before the right of the body and close enough to reach it.
        first = bisect.bisect_left(self.lefts, left - self.widest)
        last = bisect.bisect_right(self.lefts, left + body.w)
        for x, y, w, h in self.walls[first:last]:
            if x < left + body.w and left < x + w and y < body.y + body.h and body.y < y + h:
                return True
        return False

    def crash_ships(self, map_x):
        for pid in range(game.MAX_PLAYERS):
            ship = game.player(pid)
            if ship is None or not self.touches_wall(rtype.get_body(ship), map_x):
                continue
            life = rtype.get_life(ship)
            if life is not None and life.invincible > 0.0:
                continue
            game.kill_player(pid)
            game.log(f"player {pid} crashed into a wall, {game.lives(pid)} lives left")

    def stop_shots(self, map_x):
        for layer in ("missile", "enemy_missile"):
            for shot in rtype.moving(game.layer(layer)):
                if self.touches_wall(rtype.get_body(shot), map_x):
                    game.destroy(shot)

    def on_update(self, dt):
        if self.stage is None or not game.has_players():
            return
        if self.map is None or not engine.is_alive(self.map):
            self.map = game.spawn(self.stage["entity"], float(self.stage.get("start", 0)), 0.0)
            game.set_value("stage_end", 0)
        body = rtype.get_body(self.map)
        last_screen = game.FIELD_WIDTH - body.w
        body.x = max(last_screen, body.x - self.stage["speed"] * dt)
        game.set_value("map_x", body.x)
        if body.x <= last_screen and not game.value("stage_end"):
            game.set_value("stage_end", 1)
            game.log("end of the map")
        if self.walls:
            self.crash_ships(body.x)
            self.stop_shots(body.x)


def create(entity):
    return StageSystem(entity)
