# Bob: goes up and down (Bob.amplitude pixels, Bob.speed radians/s). It moves by the derivative of the bob, so
# that the camera moving the entity down is not undone.
import math

import ecs

import common


def update(dt):
    if not common.playing():
        return
    for e in ecs.query("Bob", "Transform2D"):
        bob, transform = ecs.get(e, "Bob"), ecs.transform(e)
        transform.y += bob.amplitude * bob.speed * math.cos(bob.phase) * dt
        bob.phase += bob.speed * dt
