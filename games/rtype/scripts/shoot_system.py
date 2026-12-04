# ShootSystem in Python: a player holding SHOOT fires its weapon (weapons.fire_plan): the missile, or
# the shots of its laser at its level (game.json "weapons"), every "cooldown" seconds. With the Force,
# the Force fires a missile as well, from where it is (bonus_system keeps it in front of the ship).
import game
import rtype
import weapons


class ShootSystem:
    def __init__(self, entity):
        self.entity = entity

    def fire(self, pid, name, x, y):
        """A shot whose left side is at x, centered on y."""
        if name is None:
            game.spawn_missile(pid, x, y - game.entity_size("Missile")[1] / 2.0)
        else:
            game.spawn_shot(pid, name, x, y - game.entity_size(name)[1] / 2.0)

    def on_update(self, dt):
        for pid in range(game.MAX_PLAYERS):
            ship = game.player(pid)
            if ship is None:
                continue
            body = rtype.get_body(ship)
            cooldown = max(0.0, game.cooldown(pid) - dt)

            if (game.keys(pid) & game.KEY_SHOOT) and cooldown <= 0.0:
                cooldown, shots = weapons.fire_plan(pid)
                for name in shots:
                    self.fire(pid, name, body.x + body.w, body.y + body.h / 2.0)
                if weapons.get(pid, "force"):
                    x, y, w, h = weapons.pod_box(body, "Force", 0)
                    self.fire(pid, None, x + w, y + h / 2.0)
            game.set_cooldown(pid, cooldown)


def create(entity):
    return ShootSystem(entity)
