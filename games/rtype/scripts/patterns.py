# Helpers shared by mob_system, enemy_shoot_system and boss_system: not a system itself (no scene lists it).
# Only functions and the content of entities.json here: the module globals are shared by every room, so
# what changes during a game (positions, timers) stays in the systems, which are one per room.
#
# How a monster shoots is the "shot" of its "ai" in entities.json (see docs/entities.md):
#   "shot": { "pattern": "straight" }                          the default: one missile to the left
#   "shot": { "pattern": "aimed" }                             one missile toward the nearest player
#   "shot": { "pattern": "spread", "count": 5, "angle": 60 }   a fan of count missiles over angle degrees,
#                                                              toward the nearest player ("aim": false: left)
#   "shot": { "pattern": "ring", "count": 12 }                 count missiles all around
#   "shot": { "pattern": "burst", "count": 3, "interval": 0.15 }  count aimed missiles in a row
# Every pattern takes "speed" (pixels/s, default: the speed of EnemyMissile in entities.json).
import bisect
import json
import math
import os
import random

import game
import rtype

_entities = None
_walls = {}   # walls file -> walls, the same for every room playing that level


def entities():
    """The entries of entities.json by name (read once: the file is the same for every room)."""
    global _entities
    if _entities is None:
        # entities.json is at the repository root, the folder above scenes/.
        root = os.path.dirname(os.path.dirname(os.path.abspath(game.scene_path())))
        with open(os.path.join(root, "entities.json")) as entities_file:
            _entities = {entity["name"]: entity for entity in json.load(entities_file)["entities"]}
    return _entities


def bosses():
    """Names of the bosses of entities.json ("boss": true), in the order of the file."""
    return [name for name, entity in entities().items() if entity.get("boss")]


def ai_of(name):
    """The "ai" of an entity of entities.json, {} if it has none."""
    entity = entities().get(name) if name else None
    return entity.get("ai", {}) if entity else {}


def center(body):
    return body.x + body.w / 2.0, body.y + body.h / 2.0


def nearest_player(x, y):
    """The center of the ship closest to (x, y), None without a ship."""
    best = None
    best_distance = 0.0
    for pid in range(game.MAX_PLAYERS):
        ship = game.player(pid)
        if ship is None:
            continue
        px, py = center(rtype.get_body(ship))
        distance = (px - x) ** 2 + (py - y) ** 2
        if best is None or distance < best_distance:
            best = (px, py)
            best_distance = distance
    return best


def aim(x, y):
    """Unit vector from (x, y) toward the nearest player; to the left without a ship."""
    target = nearest_player(x, y)
    if target is None:
        return -1.0, 0.0
    dx, dy = target[0] - x, target[1] - y
    length = math.hypot(dx, dy)
    if length < 1.0:
        return -1.0, 0.0
    return dx / length, dy / length


def rotate(direction, degrees):
    angle = math.radians(degrees)
    c, s = math.cos(angle), math.sin(angle)
    return direction[0] * c - direction[1] * s, direction[0] * s + direction[1] * c


def directions(shot, x, y):
    """The unit vectors of the missiles of one shot fired from (x, y). A burst gives one of its missiles."""
    pattern = shot.get("pattern", "straight")
    if pattern in ("aimed", "burst"):
        return [aim(x, y)]
    if pattern == "spread":
        count = max(1, int(shot.get("count", 3)))
        middle = aim(x, y) if shot.get("aim", True) else (-1.0, 0.0)
        if count == 1:
            return [middle]
        angle = float(shot.get("angle", 45.0))
        return [rotate(middle, -angle / 2.0 + angle * i / (count - 1)) for i in range(count)]
    if pattern == "ring":
        count = max(1, int(shot.get("count", 8)))
        return [rotate((-1.0, 0.0), 360.0 * i / count) for i in range(count)]
    return [(-1.0, 0.0)]


class Walls:
    """The walls of a map, (x, y, w, h) in field pixels with the map at x = 0, sorted by x (as stage_system
    reads them), and what finds those near a body quickly."""

    def __init__(self, rects):
        self.rects = sorted(rects)
        self.lefts = [rect[0] for rect in self.rects]
        self.widest = max((rect[2] for rect in self.rects), default=0.0)

    def near(self, left, width):
        """The walls that may overlap the map columns [left, left + width)."""
        first = bisect.bisect_left(self.lefts, left - self.widest)
        last = bisect.bisect_right(self.lefts, left + width)
        return [rect for rect in self.rects[first:last] if rect[0] < left + width and left < rect[0] + rect[2]]

    def touches_box(self, x, y, w, h):
        """Whether a box of the field overlaps a wall, the map drawn at game.value("map_x")."""
        return any(wy < y + h and y < wy + wh for _, wy, _, wh in self.near(x - game.value("map_x"), w))

    def touches(self, body):
        return self.touches_box(body.x, body.y, body.w, body.h)

    def touches_at(self, body, y):
        """Whether the body would overlap a wall at the height y."""
        return self.touches_box(body.x, y, body.w, body.h)

    def free_heights(self, x, w, h):
        """The ranges [top, bottom] of y where a body w x h at field x overlaps no wall."""
        left = x - game.value("map_x")
        blocks = sorted((y, y + hh) for _, y, _, hh in self.near(left, w))
        ranges = []
        top = 0.0
        for start, end in blocks:
            if start - top >= h:
                ranges.append((top, start - h))
            top = max(top, end)
        if game.FIELD_HEIGHT - top >= h:
            ranges.append((top, game.FIELD_HEIGHT - h))
        return ranges


def walls():
    """The walls of the map of the current level; none without a map or walls."""
    with open(game.scene_path()) as scene_file:
        stage = json.load(scene_file).get("stage") or {}
    path = stage.get("walls")
    if not path:
        return Walls([])
    if path not in _walls:
        scale = stage.get("scale", 3)
        root = os.path.dirname(os.path.dirname(os.path.abspath(game.scene_path())))
        with open(os.path.join(root, path)) as walls_file:
            rects = json.load(walls_file)["rects"]
        _walls[path] = Walls([(x * scale, y * scale, w * scale, h * scale) for x, y, w, h in rects])
    return _walls[path]


def free_height(walls, x, w, h):
    """A random y where a body w x h at field x overlaps no wall (anywhere if there is no such place)."""
    ranges = walls.free_heights(x, w, h)
    if not ranges:
        return random.uniform(0.0, game.FIELD_HEIGHT - h)
    sizes = [bottom - top + 1.0 for top, bottom in ranges]
    top, bottom = random.choices(ranges, sizes)[0]
    return random.uniform(top, bottom)


def ground(walls, body, side):
    """Height a body standing on the floor ("floor") or hanging from the ceiling ("ceiling") takes: on the
    walls of the map that touch the bottom (or the top) of the field under (or over) it, piled up, else on
    the edge of the field. A wall floating in the middle (a big ship of the map) is not a floor: the body
    walks under it. game.value("map_x") places the map."""
    under = walls.near(body.x - game.value("map_x"), body.w)
    if side == "ceiling":
        edge = 0.0
        for x, y, w, h in sorted(under, key=lambda wall: wall[1]):
            if y <= edge + 0.5:
                edge = max(edge, y + h)
        return edge
    edge = game.FIELD_HEIGHT
    for x, y, w, h in sorted(under, key=lambda wall: -(wall[1] + wall[3])):
        if y + h >= edge - 0.5:
            edge = min(edge, y)
    return edge - body.h
