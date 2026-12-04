# LifeSystem in Python: counts down the invincibility of every entity owning a Life.
# Replaces the C++ LifeSystem when the server is built with scripting.
import rtype


class LifeSystem:
    def __init__(self, entity):
        self.entity = entity

    def on_update(self, dt):
        for life in rtype.lives():
            life.invincible = max(0.0, life.invincible - dt)


def create(entity):
    return LifeSystem(entity)
