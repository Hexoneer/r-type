# Hud: the score and the messages of the title and of the end, shown by changing the text of the entities with
# HudText (their "role": score, message or hint). All the wording is in the HudConfig.
import ecs

import common


def show(role, text):
    for thing in ecs.query("HudText", "Text"):
        if ecs.get(thing, "HudText").role == role:
            ecs.text(thing).text = text


def update(dt):
    state, config = common.game(), common.config("HudConfig")
    score = f"{config.score_label} {int(state.score)}"
    if state.phase == "title":
        show("score", f"{config.best_label} {state.best}")
        show("message", config.title)
        show("hint", config.title_hint)
    elif state.phase == "playing":
        show("score", score)
        show("message", "")
        show("hint", "")
    else:
        show("score", f"{score}   {config.best_label} {state.best}")
        show("message", config.dead)
        show("hint", config.dead_hint)
