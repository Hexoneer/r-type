# BonusSystem in Python: what the players get from the items (see weapons.py for the values).
#  - the items dropped by the monsters drift to the left with the map, and go once off the field;
#    hit_system gives them to the player who touches them;
#  - the Force stays in front of the ship and the Bits above and below it: they block the enemy
#    missiles and hurt the monsters they touch (hit_system);
#  - each speed-up makes the ship "speed_step" faster (game.json "bonus");
#  - a dead ship loses all of it, as in R-Type.
import engine
import game
import rtype
import weapons


class BonusSystem:
    def __init__(self, entity):
        self.entity = entity
        self.items = game.layer("bonus")
        _, bonus = weapons.config()
        self.speed_step = bonus.get("speed_step", 0.25)
        ship = weapons.entity(weapons.player_entity()).get("components", {})
        self.base_speed = ship.get("Velocity", {}).get("speed", 600.0)
        self.pods = {}   # player id -> [Force or None, Bit, Bit...]

    def move_items(self, dt):
        for h in rtype.moving(self.items):
            body = rtype.get_body(h)
            body.x -= rtype.get_velocity(h).advance(dt)
            if body.x + body.w < 0.0:
                game.destroy(h)

    def drop_pods(self, pid):
        for pod in self.pods.pop(pid, []):
            if pod is not None and engine.is_alive(pod):
                game.destroy(pod)

    def place(self, pid, pod, name, index, ship):
        """The pod of that name and index, created if missing, moved next to the ship."""
        x, y, _, _ = weapons.pod_box(ship, name, index)

        if pod is None or not engine.is_alive(pod):
            return game.spawn_shot(pid, name, x, y)
        body = rtype.get_body(pod)
        body.x, body.y = x, y
        return pod

    def update_pods(self, pid, ship):
        pods = self.pods.setdefault(pid, [None])
        body = rtype.get_body(ship)
        bits = weapons.get(pid, "bits")

        if weapons.get(pid, "force"):
            pods[0] = self.place(pid, pods[0], "Force", 0, body)
        while len(pods) > bits + 1:
            pod = pods.pop()
            if pod is not None and engine.is_alive(pod):
                game.destroy(pod)
        while len(pods) < bits + 1:
            pods.append(None)
        for i in range(bits):
            pods[i + 1] = self.place(pid, pods[i + 1], "Bit", i, body)

    def on_update(self, dt):
        self.move_items(dt)
        for pid in range(game.MAX_PLAYERS):
            ship = game.player(pid)
            if ship is None:
                # Dead (or gone): everything is lost.
                if weapons.has_anything(pid):
                    weapons.reset(pid)
                self.drop_pods(pid)
                continue
            self.update_pods(pid, ship)
            velocity = rtype.get_velocity(ship)
            if velocity is not None:
                velocity.speed = self.base_speed * (1.0 + self.speed_step * weapons.get(pid, "speed"))


def create(entity):
    return BonusSystem(entity)
