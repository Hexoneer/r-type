# HitSystem in Python: applies the damage of the collisions found by the CollisionSystem.
# Runs in Phase::Physics, right after it, so it reads the collisions of the current tick.
#  - player shot / monster: the shot is destroyed, the monster loses 1 HP and, if it dies, its Reward
#    goes to the player who fired the shot (and maybe an item: weapons.drop). A piercing shot
#    ("shot": {"pierce": true} in entities.json, the helix laser) goes on, and hits each monster once;
#  - player / monster or enemy missile: the monster (or missile) is destroyed, the player loses
#    1 HP and becomes invincible for a short time. A boss ("boss": true in entities.json) is not
#    destroyed by a ship: only shots wear it down;
#  - Force or Bit / enemy missile: the missile is destroyed (they are shields);
#  - Force or Bit / monster: the monster loses 1 HP every "pod_hit_every" seconds of contact;
#  - player / item: the player gets what the item gives (weapons.pickup), the item goes;
#  - with the "friendly_fire" rule of the room (rules.json): player shot / another player, the shot is destroyed
#    and the player loses 1 HP (no points). A ship is never hit by its own shots.
import engine
import game
import rtype
import rules
import weapons


class HitSystem:
    def __init__(self, entity):
        self.entity = entity
        # Which layers collide is declared in entities.json ("collisions"): only what a hit does is here.
        self.player = game.layer("player")
        self.missile = game.layer("missile")
        self.monster = game.layer("monster")
        self.enemy_missile = game.layer("enemy_missile")
        self.force = game.layer("force")
        self.bonus = game.layer("bonus")
        self.pod_hit_every = weapons.config()[1].get("pod_hit_every", 0.25)
        self.clock = 0.0
        self.pierced = {}    # piercing shot -> monsters it already hit
        self.pod_hits = {}   # (pod, monster) -> time of the last hit
        # Not in entities.json: the shots of the players only touch the ships in the rooms that ask for it.
        self.friendly_fire = bool(rules.get("friendly_fire", 0))
        if self.friendly_fire:
            game.allow_collision(self.missile, self.player)

    def owner(self, shot):
        owner = rtype.get_owner(shot)
        return owner.player_id if owner is not None else None

    def shot_hits(self, shot, monster):
        shooter = self.owner(shot)   # read before the shot is destroyed

        if weapons.entity(game.entity_name(shot)).get("shot", {}).get("pierce"):
            hit = self.pierced.setdefault(shot, set())
            if monster in hit:
                return
            hit.add(monster)
        else:
            game.destroy(shot)
        weapons.damage(monster, 1, shooter)

    def friendly_hit(self, shot, ship):
        if not self.friendly_fire or self.owner(shot) == game.player_of(ship):
            return
        game.destroy(shot)
        weapons.damage(ship, 1)

    def pod_hits_monster(self, pod, monster):
        last = self.pod_hits.get((pod, monster))
        if last is not None and self.clock - last < self.pod_hit_every:
            return
        self.pod_hits[(pod, monster)] = self.clock
        weapons.damage(monster, 1, self.owner(pod))

    def forget_dead(self):
        self.pierced = {s: hit for s, hit in self.pierced.items() if engine.is_alive(s)}
        self.pod_hits = {k: t for k, t in self.pod_hits.items()
                         if engine.is_alive(k[0]) and engine.is_alive(k[1]) and self.clock - t < 5.0}

    def on_update(self, dt):
        self.clock += dt
        # An entity may appear in several events of the same tick: the dead ones are skipped.
        for a, b, layer_a, layer_b in game.collisions():
            if not engine.is_alive(a) or not engine.is_alive(b):
                continue
            # The lower layer number comes first: whatever the order of "layers", a is the
            # shot, the player or the pod below.
            if {layer_a, layer_b} == {self.missile, self.player}:
                self.friendly_hit(a, b) if layer_a == self.missile else self.friendly_hit(b, a)
                continue
            if layer_b in (self.missile, self.player, self.force):
                a, b, layer_a, layer_b = b, a, layer_b, layer_a
            if layer_a == self.missile and layer_b == self.monster:
                self.shot_hits(a, b)
            elif layer_a == self.player and layer_b == self.bonus:
                pid = game.player_of(a)
                if pid is not None:
                    weapons.pickup(pid, game.entity_name(b))
                game.destroy(b)
            elif layer_a == self.player and layer_b in (self.monster, self.enemy_missile):
                if not weapons.entity(game.entity_name(b)).get("boss"):
                    game.destroy(b)
                weapons.damage(a, 1)
            elif layer_a == self.force and layer_b == self.enemy_missile:
                game.destroy(b)
            elif layer_a == self.force and layer_b == self.monster:
                self.pod_hits_monster(a, b)
        if int(self.clock) != int(self.clock - dt):
            self.forget_dead()


def create(entity):
    return HitSystem(entity)
