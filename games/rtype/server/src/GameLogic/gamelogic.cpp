/*
** R-Type
** File description:
** gamelogic
*/

#include "gamelogic.hpp"
#include "components/Life.hpp"
#include "components/NetId.hpp"
#include "components/Owner.hpp"
#include "Rigidbody2D.hpp"
#include "../Log.hpp"
#include "rules/RuleSet.hpp"
#include <filesystem>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

using namespace rtype::protocol;

namespace {
    // The values of the players ("player0.laser"...): kept from a level to the next, cleared by a new game.
    bool isPlayerValue(const std::string& name)
    {
        return name.rfind("player", 0) == 0;
    }

    const Rigidbody2D& body(Registry& r, EntityHandle h)
    {
        return *static_cast<const Rigidbody2D*>(r.getComponent(h, typeid(Rigidbody2D)));
    }

    const NetId& netId(Registry& r, EntityHandle h)
    {
        return *static_cast<const NetId*>(r.getComponent(h, typeid(NetId)));
    }
}

Parser gamelogic::loadEntities(const std::string& entitiesFile)
{
    Parser entities;

    physics::loadEntities(entities, entitiesFile);
    // The kind travels in one byte.
    if (entities.names().size() > 256)
        throw std::runtime_error(entitiesFile + ": more than 256 entities");
    return entities;
}

std::pair<float, float> gamelogic::entitySize(const std::string& name) const
{
    const nlohmann::json& components = _entities.components(name);

    if (!components.contains("Rigidbody2D"))
        throw std::runtime_error("entity \"" + name + "\" has no Rigidbody2D");
    return {components["Rigidbody2D"].at("w").get<float>(), components["Rigidbody2D"].at("h").get<float>()};
}

EntityHandle gamelogic::spawn(Registry& registry, const std::string& name, float x, float y, uint32_t id)
{
    EntityHandle handle = _entities.spawn(name, registry);
    const EntityKind kind = static_cast<EntityKind>(_entities.index(name));

    if (Rigidbody2D* hitbox = registry.getComponent<Rigidbody2D>(handle))
        hitbox->setPosition(x, y);

    registry.addComponent(handle, std::make_unique<NetId>(id, kind));
    const Rigidbody2D& b = body(registry, handle);

    _spawned.push_back(EntitySpawnMsg{id, kind, b.box.x, b.box.y});
    return handle;
}

void gamelogic::spawnMob(Registry& registry, float x, float y)
{
    spawnMonster(registry, _rules.defaultMonster, x, y);
}

bool gamelogic::spawnMonster(Registry& registry, const std::string& name, float x, float y)
{
    // Not a ship or a missile: a script or a cheat only sends monsters.
    if (!_entities.has(name) || _entities.components(name).value("Rigidbody2D", nlohmann::json::object()).value("layer", "") != "monster")
        return false;
    spawn(registry, name, x, y, _nextNetId++);
    return true;
}

EntityHandle gamelogic::spawnEntity(Registry& registry, const std::string& name, float x, float y)
{
    return spawn(registry, name, x, y, _nextNetId++);
}

std::optional<std::string> gamelogic::nameOf(Registry& registry, EntityHandle handle) const
{
    if (const NetId* netId = registry.getComponent<NetId>(handle))
        return netId->kind < _entities.names().size() ? std::optional<std::string>(_entities.names()[netId->kind]) : std::nullopt;
    return std::nullopt;
}

void gamelogic::spawnMissile(Registry& registry, uint8_t playerId, float x, float y)
{
    spawnShot(registry, playerId, _rules.missile, x, y);
}

EntityHandle gamelogic::spawnShot(Registry& registry, uint8_t playerId, const std::string& name, float x, float y)
{
    EntityHandle shot = spawn(registry, name, x, y, _nextNetId++);

    registry.addComponent(shot, std::make_unique<Owner>(playerId));
    return shot;
}

EntityHandle gamelogic::spawnEnemyMissile(Registry& registry, float x, float y)
{
    return spawn(registry, _rules.enemyMissile, x, y, _nextNetId++);
}

void gamelogic::loadRuleDefaults(const std::string& path)
{
    if (!std::filesystem::is_regular_file(path))
        return;
    const rtype::rules::RuleSet set = rtype::rules::RuleSet::load(path);

    _roomRules = set.named(set.defaults());
}

void gamelogic::setRoomRules(const std::unordered_map<std::string, int>& values)
{
    for (const auto& [name, value] : values)
        _roomRules[name] = value;
}

std::optional<int> gamelogic::rule(const std::string& name) const
{
    auto it = _roomRules.find(name);

    return it == _roomRules.end() ? std::nullopt : std::optional<int>(it->second);
}

int gamelogic::startLives() const
{
    return std::max(1, rule("lives").value_or(_rules.lives));
}

void gamelogic::addPlayer(Registry& registry, uint8_t playerId, const std::string& username)
{
    if (playerId >= MAX_PLAYERS)
        return;
    if (_players[playerId].connected)
        removePlayer(registry, playerId);
    PlayerSlot& slot = _players[playerId];

    slot = PlayerSlot{};
    slot.connected = true;
    slot.username = username;
    slot.lives = startLives();
    slot.ship = spawnShip(registry, playerId);
}

EntityHandle gamelogic::spawnShip(Registry& registry, uint8_t playerId)
{
    return spawn(registry, _rules.playerEntity, _rules.startX, _rules.startY + _rules.startSpacing * playerId, playerId);
}

void gamelogic::removePlayer(Registry& registry, uint8_t playerId)
{
    if (playerId >= MAX_PLAYERS || !_players[playerId].connected)
        return;
    finishGame(playerId);
    if (_players[playerId].ship)
        destroy(registry, *_players[playerId].ship);
    _players[playerId] = PlayerSlot{};
}

void gamelogic::killPlayer(Registry& registry, uint8_t playerId)
{
    if (playerId >= MAX_PLAYERS || !_players[playerId].ship)
        return;
    PlayerSlot& slot = _players[playerId];

    destroy(registry, *slot.ship);
    slot.ship.reset();
    slot.lives = std::max(0, slot.lives - 1);
    slot.respawn = _rules.respawnDelay;
    if (slot.lives == 0)
        finishGame(playerId);
}

void gamelogic::respawnPlayer(Registry& registry, uint8_t playerId)
{
    if (playerId >= MAX_PLAYERS || !_players[playerId].connected || _players[playerId].ship)
        return;
    PlayerSlot& slot = _players[playerId];

    slot.ship = spawnShip(registry, playerId);
    slot.cooldown = 0.f;
    static_cast<Life*>(registry.getComponent(*slot.ship, typeid(Life)))->invincible = _rules.spawnProtection;
}

bool gamelogic::connected(uint8_t playerId) const
{
    return playerId < MAX_PLAYERS && _players[playerId].connected;
}

int gamelogic::lives(uint8_t playerId) const
{
    return playerId < MAX_PLAYERS ? _players[playerId].lives : 0;
}

float& gamelogic::respawnTimer(uint8_t playerId)
{
    return _players[playerId].respawn;
}

bool gamelogic::isGameOver() const
{
    return hasPlayers() && std::none_of(_players.begin(), _players.end(),
        [](const PlayerSlot& p) { return p.connected && (p.ship || p.lives > 0); });
}

void gamelogic::clearWorld(Registry& registry)
{
    for (EntityHandle h : registry.getEntitiesWith({typeid(NetId)}))
        if (!playerOf(h))
            destroy(registry, h);
}

void gamelogic::restart(Registry& registry)
{
    clearWorld(registry);
    // A new game: the players lose what they kept from level to level (their weapons).
    std::erase_if(_values, [](const auto& value) { return isPlayerValue(value.first); });
    _bossLife = 0;   // the boss went with the world
    for (uint8_t id = 0; id < MAX_PLAYERS; ++id) {
        if (!_players[id].connected)
            continue;
        finishGame(id);
        _players[id].lives = startLives();
        _players[id].score = 0;
        respawnPlayer(registry, id);
    }
    ++_round;
}

void gamelogic::nextLevel(Registry& registry, const std::string& sceneFile)
{
    clearWorld(registry);
    _sceneFile = sceneFile;
    // The values of the level go, the ones of the players (their weapons) stay.
    std::erase_if(_values, [](const auto& value) { return !isPlayerValue(value.first); });
    _bossLife = 0;
    for (uint8_t id = 0; id < MAX_PLAYERS; ++id) {
        if (!_players[id].connected)
            continue;
        // Back at the start of the new map, protected like after a respawn; a dead one respawns as usual.
        if (_players[id].ship) {
            destroy(registry, *_players[id].ship);
            _players[id].ship.reset();
            respawnPlayer(registry, id);
        }
    }
    ++_round;
}

float gamelogic::value(const std::string& name) const
{
    const auto it = _values.find(name);

    return it == _values.end() ? 0.f : it->second;
}

void gamelogic::setLives(uint8_t playerId, int lives)
{
    if (playerId < MAX_PLAYERS && _players[playerId].connected)
        _players[playerId].lives = std::max(0, lives);
}

uint32_t gamelogic::score(uint8_t playerId) const
{
    return playerId < MAX_PLAYERS ? _players[playerId].score : 0;
}

void gamelogic::addScore(uint8_t playerId, uint32_t points)
{
    if (playerId < MAX_PLAYERS && _players[playerId].connected)
        _players[playerId].score += points;
}

rtype::protocol::GameStatusMsg gamelogic::status() const
{
    rtype::protocol::GameStatusMsg status;

    status.gameOver = isGameOver();
    for (uint8_t id = 0; id < MAX_PLAYERS; ++id) {
        if (!_players[id].connected)
            continue;
        const int lives = std::clamp(_players[id].lives, 0, 255);

        status.players.push_back({id, static_cast<uint8_t>(lives), _players[id].score, _players[id].username, _players[id].paused});
    }
    status.boss = _bossLife;
    return status;
}

void gamelogic::log(const std::string& message) const
{
    rtype::server::LogLine() << "[room " << _roomId << "] " << message;
}

uint32_t gamelogic::round() const
{
    return _round;
}

void gamelogic::setInput(uint8_t playerId, uint8_t keys)
{
    if (playerId >= MAX_PLAYERS)
        return;
    // KEY_PAUSE is not for the ship: the scripts only see the real keys.
    _players[playerId].keys = keys & ALL_KEYS_MASK & ~KEY_PAUSE;
    _players[playerId].paused = (keys & KEY_PAUSE) != 0;
}

uint8_t gamelogic::keys(uint8_t playerId) const
{
    return playerId < MAX_PLAYERS ? _players[playerId].keys : 0;
}

std::optional<EntityHandle> gamelogic::player(uint8_t playerId) const
{
    if (playerId >= MAX_PLAYERS)
        return std::nullopt;
    return _players[playerId].ship;
}

std::optional<uint8_t> gamelogic::playerOf(EntityHandle ship) const
{
    for (uint8_t id = 0; id < MAX_PLAYERS; ++id)
        if (_players[id].ship == ship)
            return id;
    return std::nullopt;
}

float& gamelogic::cooldown(uint8_t playerId)
{
    return _players[playerId].cooldown;
}

bool gamelogic::hasPlayers() const
{
    return std::any_of(_players.begin(), _players.end(),
        [](const PlayerSlot& p) { return p.connected; });
}

bool gamelogic::paused() const
{
    return std::any_of(_players.begin(), _players.end(),
        [](const PlayerSlot& p) { return p.connected && p.paused; });
}

void gamelogic::destroy(Registry& registry, EntityHandle handle)
{
    if (!registry.isAlive(handle))
        return;
    const uint32_t id = netId(registry, handle).id;
    auto spawned = std::find_if(_spawned.begin(), _spawned.end(),
        [id](const EntitySpawnMsg& msg) { return msg.entityId == id; });

    if (spawned != _spawned.end())
        _spawned.erase(spawned);
    else
        _destroyed.push_back(id);
    registry.destroyEntity(handle);
}

std::vector<EntitySpawnMsg> gamelogic::snapshot(Registry& registry) const
{
    std::vector<EntitySpawnMsg> out;

    registry.each<NetId, Rigidbody2D>([&](EntityHandle, NetId& n, Rigidbody2D& b) {
        out.push_back(EntitySpawnMsg{n.id, n.kind, b.box.x, b.box.y});
    });
    return out;
}

std::vector<EntityState> gamelogic::states(Registry& registry) const
{
    std::vector<EntityState> out;

    registry.each<NetId, Rigidbody2D>([&](EntityHandle, NetId& n, Rigidbody2D& b) {
        out.push_back(EntityState{n.id, b.box.x, b.box.y});
    });
    return out;
}

std::vector<EntitySpawnMsg> gamelogic::takeSpawned()
{
    return std::exchange(_spawned, {});
}

std::vector<uint32_t> gamelogic::takeDestroyed()
{
    return std::exchange(_destroyed, {});
}

std::vector<std::pair<std::string, uint32_t>> gamelogic::takeFinishedScores()
{
    return std::exchange(_finishedScores, {});
}

void gamelogic::finishGame(uint8_t playerId)
{
    const PlayerSlot& slot = _players[playerId];

    if (!slot.username.empty() && slot.score > 0)
        _finishedScores.emplace_back(slot.username, slot.score);
}
