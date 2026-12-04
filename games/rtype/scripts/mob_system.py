# MobSystem in Python: monsters go left at their Velocity and vanish once off the field.
# How they move is the "ai" of their entry in entities.json (ignored by the server components), so a
# new monster needs no code (docs/entities.md):
#   "ai": { "move": "straight" }                                  the default: only left
#   "ai": { "move": "wave", "amplitude": 90, "speed": 3.0 }       waves around the height it appeared at
#                                                                  (amplitude in pixels, speed in radians/s)
#   "ai": { "move": "chase", "speed": 160 }                       slides toward the height of the nearest
#                                                                  player (speed in pixels/s)
#   "ai": { "move": "zigzag", "speed": 220 }                      bounces between the top and the bottom of
#                                                                  the field and on the walls (speed in pixels/s)
#   "ai": { "move": "dive", "stop_x": 900, "wait": 0.8,           comes to stop_x, waits, then rushes in a
#           "speed": 650 }                                         straight line where the nearest player was
#                                                                  (crashing into a wall in its way)
#   "ai": { "move": "ground", "side": "floor" }                   walks at its Velocity on the floor: the top of
#                                                                  the walls of the map under it, else the bottom
#                                                                  of the field ("ceiling": hangs from the top)
#   "ai": { "move": "snake", "segment": "SnakeBody",              a head waving like "wave", followed by
#           "segments": 6, "gap": 0.12, ... }                      `segments` monsters `segment` on its path,
#                                                                  gap seconds apart; they go on straight once
#                                                                  the head is killed
# Monsters spawned as segments ("move": "segment") are only moved by their head.
# A flying monster does not go into the walls of the map, where the shots of the players could not reach it:
# going up or down it stops at them, a wall in its way it flies around (it slides toward the nearest way
# through). Only one already in a wall (spawned in it by a script) crosses it, and one that found no way
# through for STUCK_TIME seconds (a closed wall, as at the end of a map that stopped scrolling) goes into it,
# so it never stays behind the wall for good.
import math
import random

import engine
import game
import patterns
import rtype

WAVE_AMPLITUDE = 90.0   # defaults of a "wave"
WAVE_SPEED = 3.0
CHASE_SPEED = 160.0     # default of a "chase"
ZIGZAG_SPEED = 220.0    # default of a "zigzag"
DIVE_WAIT = 0.8         # defaults of a "dive"
DIVE_SPEED = 650.0
SNAKE_SEGMENTS = 6      # defaults of a "snake"
SNAKE_GAP = 0.12
SLIDE_SPEED = 260.0     # pixels/s a flying monster slides up or down along a wall in its way
STUCK_TIME = 1.5        # seconds a flying monster stays blocked by a wall before it crosses it


class MobSystem:
    def __init__(self, entity):
        self.entity = entity
        self.waves = {}    # monster -> [middle height, phase]
        self.zigzags = {}  # monster -> vertical direction (1 down, -1 up)
        self.dives = {}    # monster -> [state ("come", "wait", "rush"), seconds left, dx, dy]
        self.snakes = {}   # head -> {"trail": [(time, x, y)...], "time": seconds, "segments": [monster...]}
        self.orphans = set()   # segments whose head is gone: they go on straight
        self.blocked = {}  # monster -> seconds it has been stopped by a wall in its way
        self.walls = patterns.walls()   # the ground of "ground" monsters

    def wave(self, h, body, ai, dt):
        amplitude = ai.get("amplitude", WAVE_AMPLITUDE)
        state = self.waves.get(h)
        if state is None:
            # Room for the whole wave inside the field.
            middle = min(max(body.y, amplitude), game.FIELD_HEIGHT - body.h - amplitude)
            state = self.waves[h] = [middle, random.uniform(0.0, 2.0 * math.pi)]
        state[1] += ai.get("speed", WAVE_SPEED) * dt
        self.move_y(body, state[0] + amplitude * math.sin(state[1]))

    def move_y(self, body, y):
        """Moves a flying monster up or down, unless that puts it in a wall of the map: it stops at the wall.
        Whether it moved."""
        old = body.y
        body.y = min(max(y, 0.0), game.FIELD_HEIGHT - body.h)
        if self.walls.touches(body) and not self.walls.touches_at(body, old):
            body.y = old
            return False
        return True

    def avoid_or_cross(self, h, body, old_x, old_y, dt):
        """avoid(), unless the monster has been blocked for STUCK_TIME: then it goes into the wall (and, being
        in it, crosses it). How much it went up or down."""
        if self.blocked.get(h, 0.0) >= STUCK_TIME:
            self.blocked.pop(h)
            return 0.0
        wanted = body.x
        dy = self.avoid(body, old_x, old_y, dt)
        if body.x > wanted:
            self.blocked[h] = self.blocked.get(h, 0.0) + dt
        else:
            self.blocked.pop(h, None)
        return dy

    def avoid(self, body, old_x, old_y, dt):
        """A flying monster that moved into a wall of the map (it was not in one) goes back, and slides up or
        down toward the nearest way through at the place it wanted to go: it flies around the walls instead
        of hiding in them, where the shots of the players cannot reach it. How much it went up or down."""
        if not self.walls.touches(body) or self.walls.touches_box(old_x, old_y, body.w, body.h):
            return 0.0
        wanted = body.x
        body.x = old_x
        if self.walls.touches(body):
            body.y = old_y
        ranges = self.walls.free_heights(wanted, body.w, body.h)
        if not ranges:
            return body.y - old_y
        target = min((min(max(body.y, top), bottom) for top, bottom in ranges), key=lambda y: abs(y - body.y))
        step = SLIDE_SPEED * dt
        y = body.y + max(-step, min(step, target - body.y))
        if not self.walls.touches_at(body, y):
            body.y = y
        return body.y - old_y

    def chase(self, body, ai, dt):
        target = patterns.nearest_player(*patterns.center(body))
        if target is None:
            return
        speed = ai.get("speed", CHASE_SPEED) * dt
        step = max(-speed, min(speed, target[1] - (body.y + body.h / 2.0)))
        self.move_y(body, body.y + step)

    def zigzag(self, h, body, ai, dt):
        direction = self.zigzags.setdefault(h, random.choice((-1.0, 1.0)))
        moved = self.move_y(body, body.y + direction * ai.get("speed", ZIGZAG_SPEED) * dt)
        # Bounces on the edges of the field and on the walls.
        if not moved or body.y <= 0.0 or body.y + body.h >= game.FIELD_HEIGHT:
            self.zigzags[h] = 1.0 if body.y <= 0.0 else -1.0 if body.y + body.h >= game.FIELD_HEIGHT else -direction

    def dive(self, h, body, ai, dt):
        state = self.dives.setdefault(h, ["come", 0.0, -1.0, 0.0])
        if state[0] == "come":
            body.x -= rtype.get_velocity(h).advance(dt)
            if body.x <= ai.get("stop_x", game.FIELD_WIDTH * 0.7):
                state[0], state[1] = "wait", ai.get("wait", DIVE_WAIT)
        elif state[0] == "wait":
            state[1] -= dt
            if state[1] <= 0.0:
                # Where the nearest player is now: it can still dodge.
                state[0] = "rush"
                state[2], state[3] = patterns.aim(*patterns.center(body))
        else:
            speed = ai.get("speed", DIVE_SPEED) * dt
            body.x += state[2] * speed
            body.y += state[3] * speed

    def ground(self, h, body, ai, dt):
        body.x -= rtype.get_velocity(h).advance(dt)
        body.y = patterns.ground(self.walls, body, ai.get("side", "floor"))

    def snake(self, h, body, ai, dt):
        snake = self.snakes.get(h)
        if snake is None:
            # The segments appear behind the head, off the field on the right.
            name = ai.get("segment")
            segments = []
            if name:
                for i in range(int(ai.get("segments", SNAKE_SEGMENTS))):
                    segments.append(game.spawn(name, body.x + body.w * (i + 1), body.y))
            snake = self.snakes[h] = {"trail": [], "time": 0.0, "segments": segments}
        self.wave(h, body, ai, dt)
        snake["time"] += dt
        snake["trail"].append((snake["time"], body.x, body.y))
        gap = ai.get("gap", SNAKE_GAP)
        # The path of the last segment is all that needs to be kept.
        oldest = snake["time"] - gap * (len(snake["segments"]) + 1)
        while len(snake["trail"]) > 2 and snake["trail"][1][0] < oldest:
            snake["trail"].pop(0)
        alive = []
        for i, segment in enumerate(snake["segments"]):
            if not engine.is_alive(segment):
                continue
            alive.append(segment)
            seg_body = rtype.get_body(segment)
            when = snake["time"] - gap * (i + 1)
            past = next((point for point in snake["trail"] if point[0] >= when), snake["trail"][0])
            if past[0] > when:
                # Not that far back yet (just spawned): it comes from the right with the head.
                seg_body.x = body.x + body.w * (i + 1)
                seg_body.y = body.y
            else:
                seg_body.x = past[1] + (body.w - seg_body.w) / 2.0
                seg_body.y = past[2] + (body.h - seg_body.h) / 2.0
        snake["segments"] = alive

    def on_update(self, dt):
        alive = set()
        for h in rtype.moving(game.layer("monster")):
            body = rtype.get_body(h)
            ai = patterns.ai_of(game.entity_name(h))
            move = ai.get("move", "straight")
            alive.add(h)
            if move == "segment" and h not in self.orphans:
                continue   # moved by its head
            if move == "dive":
                old_x, old_y = body.x, body.y
                self.dive(h, body, ai, dt)
                if self.dives[h][0] != "rush":
                    self.avoid_or_cross(h, body, old_x, old_y, dt)
                elif self.walls.touches(body) and not self.walls.touches_box(old_x, old_y, body.w, body.h):
                    # Rushing into a wall: it crashes.
                    game.destroy(h)
                    alive.discard(h)
                    continue
            elif move == "ground":
                self.ground(h, body, ai, dt)
            else:
                old_x, old_y = body.x, body.y
                body.x -= rtype.get_velocity(h).advance(dt)
                if move in ("wave", "snake"):
                    if move == "snake":
                        self.snake(h, body, ai, dt)
                    else:
                        self.wave(h, body, ai, dt)
                elif move == "chase":
                    self.chase(body, ai, dt)
                elif move == "zigzag":
                    self.zigzag(h, body, ai, dt)
                planned = body.y
                if self.avoid_or_cross(h, body, old_x, old_y, dt) and h in self.waves:
                    # A wave goes on around the height it was pushed to.
                    self.waves[h][0] += body.y - planned
            # Monsters come from the right: off the field on the left they are gone. A rushing "dive" can
            # also leave by the top, the bottom, or the right (a player behind it).
            outside = body.x + body.w < 0.0
            if move == "dive" and self.dives.get(h, ["come"])[0] == "rush":
                outside = outside or body.y + body.h < 0.0 or body.y > game.FIELD_HEIGHT or body.x > game.FIELD_WIDTH
            if outside:
                game.destroy(h)
                alive.discard(h)
        # A head gone: its segments go on straight.
        for head in [head for head in self.snakes if head not in alive]:
            self.orphans.update(segment for segment in self.snakes.pop(head)["segments"] if segment in alive)
        # Forget the monsters that are gone (killed or out of the field).
        self.waves = {h: state for h, state in self.waves.items() if h in alive}
        self.zigzags = {h: d for h, d in self.zigzags.items() if h in alive}
        self.dives = {h: state for h, state in self.dives.items() if h in alive}
        self.orphans &= alive
        self.blocked = {h: t for h, t in self.blocked.items() if h in alive}


def create(entity):
    return MobSystem(entity)
