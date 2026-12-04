# Client script example, started from the terminal of an admin client:
#   script demo
# It shows a ship in the middle of the screen for 3 seconds, then stops itself.
import client
import engine


class Demo:
    def __init__(self, entity):
        self.entity = entity
        self.left = 3.0
        client.show_sprite("r-typesheet42", 600, 340, self.left)

    def on_update(self, dt):
        self.left -= dt
        if self.left <= 0.0:
            engine.destroy(self.entity)


def create(entity):
    return Demo(entity)
