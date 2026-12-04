# Player control: the keys give the wanted sideways speed, which the player reaches with its SideControl.accel;
# a dying player (Dying component) no longer answers.
import ecs

import common


def update(dt):
    if not common.playing():
        return
    for e in ecs.query("Player", "SideControl", "Kinematics"):
        control, kinematics = ecs.get(e, "SideControl"), ecs.get(e, "Kinematics")
        wanted = 0 if ecs.has(e, "Dying") else (ecs.down("right") - ecs.down("left")) * control.speed
        step = control.accel * dt
        kinematics.vx += max(-step, min(step, wanted - kinematics.vx))
        sprite = ecs.sprite(e)
        if sprite is not None and abs(kinematics.vx) > 1:
            sprite.flip_x = kinematics.vx < 0
