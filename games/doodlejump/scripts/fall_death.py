# Fall death: a player under the screen is dead (its OnFall sound is played).
import ecs

import common


def update(dt):
    if not common.playing():
        return
    for e in ecs.query("Player", "Transform2D"):
        if ecs.transform(e).y > ecs.HEIGHT:
            fall = ecs.get(e, "OnFall")
            if fall is not None and fall.sound:
                ecs.play(fall.sound)
            common.die(common.game())
