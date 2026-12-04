# Cheats in Python: the commands typed by the admin accounts ("cheat <name> [args]" in the console
# or "/cheat <name> [args]" in the chat of the client). The server checks the admin flag of the
# account before queueing them (NetServer::handleCheat); they run here, on the game of the room.
#   help                 lists the cheats
#   god                  no more damage for the player (again to stop)
#   lives <n>            sets the lives of the player
#   score <n>            gives points to the player
#   spawn [name] [n]     monsters of entities.json (default TrashMob), n times (max 20)
#   killall              destroys every monster and enemy missile
#   bonus <item>         gives an item of game.json "bonus.items" (BlueCrystal, RedCrystal, BitItem...)
#   boss <name>          calls any boss of entities.json at once (boss_system), even one no level uses
#   restart              starts a new game
import random

import game
import patterns
import rtype
import weapons

GOD_DURATION = 1.0e6     # seconds of "invincibility": more than any game
MAX_SPAWN = 20
MAX_LIVES = 99
MAX_POINTS = 1000000


class Cheats:
    def __init__(self, entity):
        self.entity = entity
        self.god = set()   # players in god mode
        self.commands = {
            "help": self.help,
            "god": self.toggle_god,
            "lives": self.lives,
            "score": self.score,
            "spawn": self.spawn,
            "killall": self.killall,
            "bonus": self.bonus,
            "boss": self.boss,
            "restart": self.restart,
        }

    def on_update(self, dt):
        for pid in self.god.copy():
            if not game.connected(pid):
                self.god.discard(pid)
                continue
            ship = game.player(pid)
            life = rtype.get_life(ship) if ship is not None else None
            if life is not None:
                life.invincible = GOD_DURATION   # a new ship after a respawn gets it too
        for pid, text in game.take_cheats():
            words = text.split()
            command = self.commands.get(words[0]) if words else None
            if command is None:
                game.say(pid, "unknown cheat, try: help")
                continue
            try:
                command(pid, words[1:])
            except (ValueError, IndexError):
                game.say(pid, "bad arguments, try: help")

    def number(self, args, maximum):
        value = int(args[0])
        if not 0 <= value <= maximum:
            raise ValueError
        return value

    def help(self, pid, args):
        game.say(pid, "cheats: god, lives <n>, score <n>, spawn [name] [n], killall, bonus <item>, boss <name>, restart")

    def toggle_god(self, pid, args):
        if pid in self.god:
            self.god.discard(pid)
            ship = game.player(pid)
            life = rtype.get_life(ship) if ship is not None else None
            if life is not None:
                life.invincible = 0.0
            game.say(pid, "god mode off")
        else:
            self.god.add(pid)
            ship = game.player(pid)
            life = rtype.get_life(ship) if ship is not None else None
            if life is not None:
                life.invincible = GOD_DURATION
            game.say(pid, "god mode on")

    def lives(self, pid, args):
        game.set_lives(pid, self.number(args, MAX_LIVES))
        game.say(pid, f"lives: {game.lives(pid)}")

    def score(self, pid, args):
        game.add_score(pid, self.number(args, MAX_POINTS))
        game.say(pid, f"score: {game.score(pid)}")

    def spawn(self, pid, args):
        name = args[0] if args and not args[0].isdigit() else "TrashMob"
        count = int(args[-1]) if args and args[-1].isdigit() else 1
        count = min(max(count, 1), MAX_SPAWN)
        try:
            height = game.entity_size(name)[1]
        except RuntimeError:
            game.say(pid, f"unknown monster '{name}'")
            return
        for _ in range(count):
            game.spawn_monster(name, game.FIELD_WIDTH, random.uniform(0.0, game.FIELD_HEIGHT - height))
        game.say(pid, f"{count} x {name}")

    def killall(self, pid, args):
        victims = rtype.moving(game.layer("monster")) + rtype.moving(game.layer("enemy_missile"))
        for h in victims:
            game.destroy(h)
        game.say(pid, f"{len(victims)} destroyed")

    def bonus(self, pid, args):
        items = list(weapons.config()[1].get("items", {}))
        if not args or args[0] not in items:
            game.say(pid, "items: " + ", ".join(items))
            return
        if game.player(pid) is None:
            game.say(pid, "no ship: wait for the respawn")
            return
        weapons.pickup(pid, args[0])
        game.say(pid, f"{args[0]}: force {weapons.get(pid, 'force')}, laser {weapons.get(pid, 'laser')} "
                      f"level {weapons.get(pid, 'level')}, bits {weapons.get(pid, 'bits')}, speed {weapons.get(pid, 'speed')}")

    def boss(self, pid, args):
        names = patterns.bosses()
        if not args or args[0] not in names:
            game.say(pid, "bosses: " + ", ".join(names))
            return
        game.set_value("boss_summon", float(names.index(args[0]) + 1))
        game.say(pid, f"boss {args[0]} (not while another one is there)")

    def restart(self, pid, args):
        game.restart()
        game.say(pid, "new game")


def create(entity):
    return Cheats(entity)
