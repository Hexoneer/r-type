# Kinematics: every entity with Kinematics and Gravity falls and moves by its speed; the ones with Wrap come
# back on the other side of the screen. prev_bottom is where the feet were a tick ago (resolve.py lands on
# what they crossed).
import ecs

import common


def update(dt):
    if not common.playing():
        return
    for e in ecs.query("Transform2D", "Kinematics", "Gravity"):
        transform, kinematics, gravity, body = ecs.transform(e), ecs.get(e, "Kinematics"), ecs.get(e, "Gravity"), ecs.body(e)
        if body is not None:
            kinematics.prev_bottom = transform.y + body.h
        kinematics.vy += gravity.value * dt
        transform.x += kinematics.vx * dt
        transform.y += kinematics.vy * dt
        if ecs.has(e, "Wrap"):
            width = body.w if body is not None else 0
            if transform.x + width < 0:
                transform.x = ecs.WIDTH
            elif transform.x > ecs.WIDTH:
                transform.x = -width
