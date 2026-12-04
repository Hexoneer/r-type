# A game with no C++: checks the Python side of the engine (components by name, queries, spawn) then lets
# check_physics.py finish by setting Counter.n to 100.
import ecs


def update(dt):
    counter_entity = ecs.query("Counter")[0]
    counter = ecs.get(counter_entity, "Counter")
    counter.n += 1
    if counter.n != 3:
        return
    markers = ecs.query("Marker")
    assert len(markers) == 1, markers
    box = markers[0]
    assert ecs.has(box, "Hit") and not ecs.has(box, "Counter")
    assert len(ecs.query("Transform2D", "Rigidbody2D", "Marker")) == 1
    # declared components: add with fields, read, write through, typo refused, remove
    added = ecs.add(box, "Counter", n=5)
    assert ecs.get(box, "Counter").n == 5 and added.n == 5
    added.n = 7
    assert ecs.get(box, "Counter").n == 7
    try:
        added.nn = 1
        raise SystemExit("a typo in a field was accepted")
    except AttributeError:
        pass
    ecs.remove(box, "Counter")
    assert ecs.get(box, "Counter") is None
    assert len(ecs.query("Counter")) == 1
    # spawn from a template, at a position
    copy = ecs.spawn("BoxA", 40, 50)
    assert ecs.transform(copy).x == 40 and ecs.body(copy).y == 50
    assert len(ecs.query("Marker")) == 2
    counter.n = 100
