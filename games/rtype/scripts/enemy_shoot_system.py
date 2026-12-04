# EnemyShootSystem in Python: a monster with a Gun fires when its cooldown reaches zero, and the enemy
# missiles fly in their direction until they leave the field.
# How a monster shoots is the "shot" of its "ai" in entities.json (patterns.py lists them). A boss with
# "phases" shoots with the "shot" of its current phase (game.value("boss_phase"), set by boss_system), and
# fires the "enter_shot" of a phase once, as the phase begins (game.value("boss_phase_shot")).
# The rules of the room (rules.json): "enemy_fire" divides the time between two shots (0%: no shot), and
# "enemy_shot_speed" multiplies the speed of the enemy missiles.
import random

import engine
import game
import patterns
import rtype
import rules


class EnemyShootSystem:
    def __init__(self, entity):
        self.entity = entity
        self.missile_w, self.missile_h = game.entity_size("EnemyMissile")
        self.speed = float(patterns.entities().get("EnemyMissile", {}).get("components", {})
                           .get("Velocity", {}).get("speed", 500.0))
        self.directions = {}   # missile -> (dx, dy, speed factor); the others go left
        self.bursts = {}       # monster -> [missiles left, seconds before the next one, shot]

    def shot_of(self, name):
        ai = patterns.ai_of(name)
        phases = ai.get("phases")
        if phases:
            phase = phases[min(len(phases) - 1, max(0, int(game.value("boss_phase"))))]
            return phase.get("shot", ai.get("shot", {}))
        return ai.get("shot", {})

    def fire(self, body, shot):
        x, y = patterns.center(body)
        factor = float(shot.get("speed", self.speed)) / self.speed if self.speed > 0.0 else 1.0
        factor *= rules.factor("enemy_shot_speed")
        for dx, dy in patterns.directions(shot, x, y):
            # From the side of the monster it fires to: in front of it, not inside.
            mx = x - self.missile_w / 2.0 + dx * (body.w / 2.0 + self.missile_w / 2.0)
            my = y - self.missile_h / 2.0 + dy * (body.h / 2.0)
            missile = game.spawn_enemy_missile(mx, my)
            if dx != -1.0 or dy != 0.0 or factor != 1.0:
                self.directions[missile] = (dx, dy, factor)

    def shoot(self, dt):
        fire_rate = rules.factor("enemy_fire")
        if fire_rate <= 0.0:
            return
        for h in rtype.guns():
            gun = rtype.get_gun(h)
            body = rtype.get_body(h)

            gun.cooldown -= dt
            if gun.cooldown > 0.0 or body.x + body.w > game.FIELD_WIDTH:
                continue
            gun.cooldown = random.uniform(gun.min, gun.max) / fire_rate
            shot = self.shot_of(game.entity_name(h))
            self.fire(body, shot)
            if shot.get("pattern") == "burst" and int(shot.get("count", 3)) > 1:
                self.bursts[h] = [int(shot.get("count", 3)) - 1, float(shot.get("interval", 0.15)), shot]

    def burst(self, dt):
        for h, state in list(self.bursts.items()):
            if not engine.is_alive(h):
                del self.bursts[h]
                continue
            state[1] -= dt
            if state[1] > 0.0:
                continue
            self.fire(rtype.get_body(h), state[2])
            state[0] -= 1
            state[1] = float(state[2].get("interval", 0.15))
            if state[0] <= 0:
                del self.bursts[h]

    def enter_phase(self):
        # A boss that changed phase: its "enter_shot", once.
        if not game.value("boss_phase_shot"):
            return
        game.set_value("boss_phase_shot", 0.0)
        for h in rtype.guns():
            phases = patterns.ai_of(game.entity_name(h)).get("phases")
            if not phases:
                continue
            phase = phases[min(len(phases) - 1, max(0, int(game.value("boss_phase"))))]
            if "enter_shot" in phase:
                self.fire(rtype.get_body(h), phase["enter_shot"])

    def move(self, dt):
        alive = {}
        for h in rtype.moving(game.layer("enemy_missile")):
            body = rtype.get_body(h)
            dx, dy, factor = self.directions.get(h, (-1.0, 0.0, 1.0))
            step = rtype.get_velocity(h).advance(dt) * factor
            body.x += dx * step
            body.y += dy * step
            if body.x + body.w < 0.0 or body.x > game.FIELD_WIDTH or body.y + body.h < 0.0 or body.y > game.FIELD_HEIGHT:
                game.destroy(h)
            elif h in self.directions:
                alive[h] = self.directions[h]
        # Forget the missiles that are gone (out of the field, or hit something).
        self.directions = alive

    def on_update(self, dt):
        self.enter_phase()
        self.shoot(dt)
        self.burst(dt)
        self.move(dt)


def create(entity):
    return EnemyShootSystem(entity)
