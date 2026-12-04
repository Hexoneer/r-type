# Physics phase: the boxes of A and B overlap, so the engine reports one collision, with the names of the layers.
import ecs

seen = False


def update(dt):
    global seen
    for a, b, layer_a, layer_b in ecs.collisions():
        assert (layer_a, layer_b) == ("a", "b"), (layer_a, layer_b)
        ecs.get(a, "Hit").count += 1
        seen = True
    counter = ecs.get(ecs.query("Counter")[0], "Counter")
    if seen and counter.n >= 100:
        assert max(ecs.get(e, "Hit").count for e in ecs.query("Hit")) >= 1
        ecs.quit()
