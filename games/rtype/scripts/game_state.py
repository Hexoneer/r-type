# GameStateSystem in Python: respawns, game over and restart.
import game

GAME_OVER_DELAY = 3.0   # seconds before a new game


class GameState:
    def __init__(self, entity):
        self.entity = entity
        self.was_playing = False
        self.game_over_timer = 0.0

    def respawn_dead_players(self, dt):
        for pid in range(game.MAX_PLAYERS):
            if not game.connected(pid) or game.player(pid) is not None or game.lives(pid) <= 0:
                continue
            timer = game.respawn_timer(pid) - dt
            game.set_respawn_timer(pid, timer)
            if timer <= 0.0:
                game.respawn_player(pid)

    def on_update(self, dt):
        if not game.has_players():
            if self.was_playing:
                game.log("no player left, clearing the world")
                game.restart()
            self.was_playing = False
            self.game_over_timer = 0.0
            return
        self.was_playing = True
        if not game.is_game_over():
            self.game_over_timer = 0.0
            self.respawn_dead_players(dt)
            return
        if self.game_over_timer <= 0.0:
            scores = "".join(f" P{p}={game.score(p)}" for p in range(game.MAX_PLAYERS) if game.connected(p))
            game.log("game over, scores:" + scores)
            self.game_over_timer = GAME_OVER_DELAY
            return
        self.game_over_timer -= dt
        if self.game_over_timer <= 0.0:
            game.log("new game")
            game.restart()


def create(entity):
    return GameState(entity)
