# Mover: goes left and right between the sides of the screen (moving platforms, flying monsters).
import ecs

import common


def update(dt):
    if not common.playing():
        return
    for e in ecs.query("Mover", "Transform2D", "Rigidbody2D"):
        mover, transform, body = ecs.get(e, "Mover"), ecs.transform(e), ecs.body(e)
        transform.x += mover.dir * mover.speed * dt
        if transform.x < 0 or transform.x + body.w > ecs.WIDTH:
            transform.x = max(0, min(transform.x, ecs.WIDTH - body.w))
            mover.dir = -mover.dir
