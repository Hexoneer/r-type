# MissileSystem in Python: player shots go right and vanish off the field.
# A shot may also go up or down: "shot": {"dy": -1.0} in entities.json moves it 1 pixel up for each pixel
# to the right; with "bounce", touching the top or the bottom of the field turns it into that entity
# (the reflect laser: ReflectUp <-> ReflectDown), still owned by the same player.
# The enemy missiles fly in the direction they were fired: enemy_shoot_system moves them.
import game
import rtype
import weapons


class MissileSystem:
    def __init__(self, entity):
        self.entity = entity

    def on_update(self, dt):
        for h in rtype.moving(game.layer("missile")):
            body = rtype.get_body(h)
            step = rtype.get_velocity(h).advance(dt)
            shot = weapons.entity(game.entity_name(h)).get("shot", {})

            body.x += step
            body.y += step * shot.get("dy", 0.0)
            if body.x > game.FIELD_WIDTH:
                game.destroy(h)
                continue
            if "bounce" in shot and (body.y < 0.0 or body.y + body.h > game.FIELD_HEIGHT):
                y = min(max(body.y, 0.0), game.FIELD_HEIGHT - body.h)
                owner = rtype.get_owner(h)
                if owner is not None:
                    game.spawn_shot(owner.player_id, shot["bounce"], body.x, y)
                game.destroy(h)


def create(entity):
    return MissileSystem(entity)
