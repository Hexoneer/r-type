# RulesSystem in Python: what the rules of the room (rules.json) change on the monsters as they come.
#  - "monster_life": the HP of each new monster, in percent (at least 1 HP). The boss is boss_system's: its
#    "boss_life" is applied as it arrives, before its life bar is set.
# The other rules are read where they act: "lives" by the server, "friendly_fire" by hit_system, "monster_count"
# by wave_system, "enemy_fire" and "enemy_shot_speed" by enemy_shoot_system, "bonus_drops" by weapons.drop.
# Listed last in the "logic" scripts of a level: the monsters spawned this tick are changed before any hit.
import engine
import game
import rtype
import rules
import weapons


class RulesSystem:
    def __init__(self, entity):
        self.entity = entity
        self.monster = game.layer("monster")
        self.seen = set()   # monsters already changed

    def on_update(self, dt):
        life_factor = rules.factor("monster_life")
        current = set()
        for h in rtype.on_layer(self.monster):
            current.add(h)
            if h in self.seen:
                continue
            life = rtype.get_life(h)
            if life is not None and life_factor != 1.0 and not weapons.entity(game.entity_name(h)).get("boss"):
                life.hp = max(1, round(life.hp * life_factor))
        # Only the living ones: a handle can be given again to a new entity.
        self.seen = current


def create(entity):
    return RulesSystem(entity)
