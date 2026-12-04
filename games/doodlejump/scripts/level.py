# Level: builds the world above the player as it climbs: platforms with a gap between them, and now and then a coin,
# a flying monster or a guard (a monster standing on a platform). Everything it creates is an entity template of
# entities.json, listed in the LevelConfig: which platforms (with a weight, and the score from which they appear),
# the gaps (growing with the score up to a limit), the chances of a coin, of a flying monster and of a guard (only
# on the kinds of platform listed in its "on").
import random

import ecs

import common


def pick_platform(config, score):
    usable = [p for p in config.platforms if score >= p.get("from_score", 0)]
    return random.choices([p["template"] for p in usable], [p["weight"] for p in usable])[0]


def spawn_start(config):
    """The platform under the player at the start of a game: its top is the feet of the player."""
    for player in ecs.query("Player", "Spawn", "Transform2D"):
        spawn, body = ecs.get(player, "Spawn"), ecs.body(player)
        start = ecs.spawn(config.start_platform, 0, spawn.y + body.h)
        ecs.transform(start).x = spawn.x + body.w / 2 - ecs.body(start).w / 2
        return spawn.y + body.h
    return None


def spawn_guard(config, template, top, left, width, score):
    """A monster standing on the platform (only on the kinds of platform allowed). True if one came."""
    guard = config.guard
    if not guard or template not in guard["on"] or score < guard.get("from_score", 0) or random.random() >= guard["chance"]:
        return False
    thing = ecs.spawn(guard["template"], 0, 0)
    body = ecs.body(thing)
    transform = ecs.transform(thing)
    transform.x = random.uniform(left, max(left, left + width - body.w))
    transform.y = top - body.h   # standing on it
    patrol = ecs.get(thing, "Patrol")
    patrol.left = left
    patrol.right = left + width
    return True


def spawn_extra(config, kind, top, left, width, score):
    extra = getattr(config, kind)
    if not extra or score < extra.get("from_score", 0) or random.random() >= extra["chance"]:
        return
    thing = ecs.spawn(extra["template"], 0, 0)
    size = ecs.body(thing).w
    transform = ecs.transform(thing)
    # a coin is on the platform, a monster anywhere in the gap
    transform.x = left + width / 2 - size / 2 if kind == "coin" else random.uniform(0, ecs.WIDTH - size)
    transform.y = top - extra["above"]


def update(dt):
    state = common.game()
    config = common.config("LevelConfig")
    platforms = ecs.query("Platform", "Transform2D")
    if platforms:
        top = min(ecs.transform(p).y for p in platforms)
    else:
        top = spawn_start(config)
        if top is None:
            return
    while top > -config.spawn_ahead:
        gap_max = min(config.gap_limit, config.gap_max + config.gap_growth * state.score)
        top -= random.uniform(config.gap_min, max(config.gap_min, gap_max))
        template = pick_platform(config, state.score)
        platform = ecs.spawn(template, 0, top)
        width = ecs.body(platform).w
        left = random.uniform(config.margin, ecs.WIDTH - width - config.margin)
        ecs.transform(platform).x = left
        if spawn_guard(config, template, top, left, width, state.score):
            continue   # no coin or flying monster next to a guard
        spawn_extra(config, "coin", top, left, width, state.score)
        spawn_extra(config, "monster", top, left, width, state.score)
