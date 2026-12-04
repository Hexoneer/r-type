# PlayerSystem in Python: moves the ships according to the keys held.
import game
import rtype


class PlayerSystem:
    def __init__(self, entity):
        self.entity = entity

    def on_update(self, dt):
        for pid in range(game.MAX_PLAYERS):
            ship = game.player(pid)
            if ship is None:
                continue
            body = rtype.get_body(ship)
            dist = rtype.get_velocity(ship).advance(dt)
            keys = game.keys(pid)

            if keys & game.KEY_UP:
                body.y -= dist
            if keys & game.KEY_DOWN:
                body.y += dist
            if keys & game.KEY_LEFT:
                body.x -= dist
            if keys & game.KEY_RIGHT:
                body.x += dist
            body.x = min(max(body.x, 0.0), game.FIELD_WIDTH - body.w)
            body.y = min(max(body.y, 0.0), game.FIELD_HEIGHT - body.h)


def create(entity):
    return PlayerSystem(entity)
