# Patrol: walks back and forth between Patrol.left and Patrol.right (the guards, on their platform).
import ecs

import common


def update(dt):
    if not common.playing():
        return
    for e in ecs.query("Patrol", "Transform2D", "Rigidbody2D"):
        patrol, transform, body = ecs.get(e, "Patrol"), ecs.transform(e), ecs.body(e)
        transform.x += patrol.dir * patrol.speed * dt
        if transform.x < patrol.left or transform.x + body.w > patrol.right:
            transform.x = max(patrol.left, min(transform.x, patrol.right - body.w))
            patrol.dir = -patrol.dir
