# Camera: the world (entities with World) scrolls down when the player climbs above a line of the screen, and
# what fell under the screen is removed. The score is the height climbed. Settings: CameraConfig.
import ecs
import engine

import common


def update(dt):
    state = common.game()
    if state.phase != "playing":
        return
    config = common.config("CameraConfig")
    line = ecs.HEIGHT * config.follow_ratio
    for player in ecs.query("Player", "Transform2D", "Kinematics"):
        shift = line - ecs.transform(player).y
        if shift > 0:
            for thing in ecs.query("World", "Transform2D"):
                ecs.transform(thing).y += shift
            ecs.get(player, "Kinematics").prev_bottom += shift   # same frame as the world
            state.score += shift * config.score_per_pixel
    for thing in ecs.query("World", "Transform2D"):
        if not ecs.has(thing, "Player") and ecs.transform(thing).y > ecs.HEIGHT + config.cull_margin:
            engine.destroy(thing)
