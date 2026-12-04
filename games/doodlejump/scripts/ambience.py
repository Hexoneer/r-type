# Ambience: a sound that goes on as long as something that makes it (an entity with Ambient) is on the screen
# (the guards growl). AmbienceConfig.sounds says, for each sound, how long it lasts ("length", seconds: it is played
# again when it ended) and its "volume" (0 to 1). When the last emitter leaves the screen, or the game is not being
# played, the sound is stopped.
import ecs

import common

left = {}   # sound -> seconds before it ends (only the ones playing)


def on_screen(thing):
    transform, body = ecs.transform(thing), ecs.body(thing)
    return transform.y + body.h > 0 and transform.y < ecs.HEIGHT


def update(dt):
    sounds = common.config("AmbienceConfig").sounds
    wanted = set()
    if common.playing():
        for thing in ecs.query("Ambient", "Transform2D", "Rigidbody2D"):
            sound = ecs.get(thing, "Ambient").sound
            if sound in sounds and on_screen(thing):
                wanted.add(sound)
    for sound in list(left):
        if sound not in wanted:
            ecs.stop(sound)
            del left[sound]
    for sound in wanted:
        left[sound] = left.get(sound, 0.0) - dt
        if left[sound] <= 0.0:   # not playing yet, or it ended: from the start
            ecs.play(sound, sounds[sound].get("volume", 1.0))
            left[sound] = sounds[sound]["length"]
