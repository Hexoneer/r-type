# Resolve (Physics phase, after the collisions of the engine; layers in game.json): what the player touches.
#  - a platform, landing from above: bounce (Platform.bounce, 1 = a normal jump), or the platform breaks (it has
#    Breakable) and there is no bounce;
#  - an enemy: the player falls and loses (it gets Dying, and lands on nothing any more), unless it lands on an enemy
#    that can be stomped (Enemy.stompable, true by default): then the enemy goes and the player bounces. The sound
#    of an enemy that kills is Enemy.hit_sound, of one that is stomped Enemy.stomp_sound;
#  - an item: picked up, Item.value is added to the score.
# Settings: ResolveConfig.tolerance (pixels the feet may be under a surface and still land on it), stomp_bounce.
import ecs
import engine

import common


def lands_on(player, other, config):
    """Falling, and the feet were above the top of `other` a tick ago."""
    kinematics = ecs.get(player, "Kinematics")
    return kinematics.vy > 0 and kinematics.prev_bottom <= ecs.body(other).y + config.tolerance


def bounce(player, other, factor):
    transform, body = ecs.transform(player), ecs.body(player)
    transform.y = ecs.body(other).y - body.h   # standing on it
    ecs.get(player, "Kinematics").vy = -ecs.get(player, "Jumper").jump_speed * factor


def knock_down(player, enemy):
    """Touched by an enemy: the player loses its speed and falls; the game ends when it leaves the screen."""
    ecs.add(player, "Dying")
    kinematics = ecs.get(player, "Kinematics")
    kinematics.vx = 0.0
    kinematics.vy = 0.0
    if enemy.hit_sound:
        ecs.play(enemy.hit_sound)


def update(dt):
    state = common.game()
    if state.phase != "playing":
        return
    config = common.config("ResolveConfig")
    for a, b, layer_a, layer_b in ecs.collisions():
        player, other, kind = (a, b, layer_b) if layer_a == "player" else (b, a, layer_a)
        if not engine.is_alive(player) or not engine.is_alive(other):
            continue   # already taken or broken by an earlier collision of this tick
        if ecs.has(player, "Dying"):
            continue   # falling: nothing catches it any more
        # What is needed of `other` is read first: a component found with ecs.get() is looked up at each use,
        # so it is gone with the entity once this one is destroyed.
        if kind == "platform" and lands_on(player, other, config):
            platform = ecs.get(other, "Platform")
            bounce_factor, sound = platform.bounce, platform.sound
            if ecs.has(other, "Breakable"):
                engine.destroy(other)
            else:
                bounce(player, other, bounce_factor)
            if sound:
                ecs.play(sound)
        elif kind == "enemy":
            enemy = ecs.get(other, "Enemy")
            stompable, stomp_sound = enemy.stompable, enemy.stomp_sound
            if stompable and lands_on(player, other, config):
                bounce(player, other, config.stomp_bounce)
                engine.destroy(other)
                if stomp_sound:
                    ecs.play(stomp_sound)
            else:
                knock_down(player, enemy)
        elif kind == "item":
            item = ecs.get(other, "Item")
            value, sound = item.value, item.sound
            state.score += value
            engine.destroy(other)
            if sound:
                ecs.play(sound)
