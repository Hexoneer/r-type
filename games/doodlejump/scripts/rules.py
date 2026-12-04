# Rules: the flow of the game (title -> playing -> dead -> playing...), the quit key and the music.
import json

import ecs
import engine

import common


def init():
    state = common.game()
    try:
        with open(state.best_file) as file:   # the best score of a previous game
            state.best = int(json.load(file).get("best", 0))
    except (OSError, ValueError):
        state.best = 0
    music = common.config("RulesConfig").music
    if music:
        ecs.play_music(music)


def restart():
    """A new game: the world of the last one is cleared, the player goes back to its start."""
    for thing in ecs.query("World"):
        if not ecs.has(thing, "Player"):
            engine.destroy(thing)
    for player in ecs.query("Player", "Spawn", "Kinematics", "Transform2D"):
        spawn, kinematics, transform = ecs.get(player, "Spawn"), ecs.get(player, "Kinematics"), ecs.transform(player)
        transform.x, transform.y = spawn.x, spawn.y
        kinematics.vx = 0.0
        kinematics.vy = 0.0
        kinematics.prev_bottom = transform.y + ecs.body(player).h
        ecs.remove(player, "Dying")


def update(dt):
    state = common.game()
    if ecs.pressed("quit"):
        ecs.quit()
    if ecs.pressed("start") and state.phase != "playing":
        if state.phase == "dead":
            restart()
        common.start(state)
