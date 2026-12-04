/*
** R-Type
** File description:
** ClientNetSystem
*/

#include "ClientNetSystem.hpp"
#include "../Controls/Controls.hpp"
#include "NetSnapshots.hpp"
#include "../Effects/Explosion.hpp"
#include "../Effects/NameTag.hpp"
#include "../Effects/ShipTilt.hpp"
#include "Animation.hpp"
#include "../Hud/HitboxOverlay.hpp"
#include "Sprite.hpp"
#include "Text.hpp"
#include "Transform2D.hpp"
#include <iostream>
#include <memory>

namespace rtype::client {

static_assert(VoiceChat::MAX_ENCODED_BYTES == protocol::MAX_VOICE_BYTES);
static_assert(VoiceChat::MAX_SPEAKERS == protocol::MAX_PLAYERS);

namespace {
    constexpr float SCOREBOARD_INTERVAL = 2.f;   // seconds between two requests on the scoreboard screen
    // Sans liste des rooms pendant ce temps, le serveur est considéré injoignable.
    constexpr float SERVER_LOST_DELAY = 3.f;

    const char *refuseReasonToString(protocol::RefuseReason reason)
    {
        switch (reason) {
            case protocol::RefuseReason::RoomFull:    return "the room is full";
            case protocol::RefuseReason::InvalidRoom: return "invalid room id";
            case protocol::RefuseReason::ServerFull:  return "the server is full";
            case protocol::RefuseReason::NotAuthenticated: return "not logged in";
            case protocol::RefuseReason::InvalidLevel: return "this level does not exist on the server";
            default:                                  return "unknown reason";
        }
    }

    const char *authErrorToString(protocol::AuthResult result)
    {
        switch (result) {
            case protocol::AuthResult::WrongPassword:   return "wrong password";
            case protocol::AuthResult::UnknownUser:     return "unknown user";
            case protocol::AuthResult::NameTaken:       return "this username is already taken";
            case protocol::AuthResult::InvalidName:     return "invalid username";
            case protocol::AuthResult::InvalidPassword: return "invalid password";
            case protocol::AuthResult::AlreadyLoggedIn: return "this account is already in use";
            case protocol::AuthResult::Banned:          return "this account is banned";
            default:                                    return "unknown reason";
        }
    }
}

ClientNetSystem::ClientNetSystem(NetClient &net, InterpolationClock &clock, ChatLog &chat, Menu &menu, const Chat &chatBox, Hud &hud, AudioSystem &audio,
                                 const InputSystem &input, GameScenes &scenes, const EntityLooks &looks, const Visuals &visuals,
                                 std::string host, uint16_t port)
    : _net(net), _clock(clock), _chat(chat), _menu(menu), _chatBox(chatBox), _hud(hud), _audio(audio), _input(input), _scenes(scenes),
      _looks(looks), _visuals(visuals), _host(std::move(host)), _port(port)
{
}

void ClientNetSystem::browseRooms(Registry &registry, Clock::Duration dt)
{
    const std::string address = _host + ":" + std::to_string(_port);

    if (!_browsing) {
        _browsing = true;
        _serverLost = false;
        _sinceRoomList = 0.f;
        // Pas de nouvel essai tant qu'on reste sur l'écran : l'adresse ne changera pas.
        if (!_net.browse(_host, _port))
            _menu.setStatus(registry, "Cannot resolve " + address);
        return;
    }
    bool received = false;

    while (std::optional<protocol::RoomListMsg> list = _net.pollRoomList()) {
        _menu.setRooms(registry, std::move(list->rooms));
        received = true;
    }
    if (received) {
        _sinceRoomList = 0.f;
        if (_serverLost) {
            _serverLost = false;
            _menu.setStatus(registry, "");
        }
        return;
    }
    _sinceRoomList += dt.count();
    if (!_serverLost && _sinceRoomList > SERVER_LOST_DELAY) {
        _serverLost = true;
        _menu.setStatus(registry, "Server unreachable at " + address);
    }
}

// On the scoreboard screen: asks the scores when it opens, then every SCOREBOARD_INTERVAL
// (the answer is not resent by the server, and the scores change with the games that end).
void ClientNetSystem::updateScoreboard(Registry &registry, Clock::Duration dt)
{
    if (_menu.screen() != Menu::Screen::Scoreboard) {
        _menu.takeScoreboardRequest();
        _scoreboardDue = false;
        return;
    }
    _sinceScoreboard += dt.count();
    if (_menu.takeScoreboardRequest() || _sinceScoreboard >= SCOREBOARD_INTERVAL)
        _scoreboardDue = true;
    // false while the network thread starts: asked again on the next tick.
    if (_scoreboardDue && _net.requestScoreboard()) {
        _scoreboardDue = false;
        _sinceScoreboard = 0.f;
    }
    while (std::optional<protocol::ScoreboardMsg> board = _net.pollScoreboard())
        _menu.setScoreboard(registry, std::move(board->entries));
}

void ClientNetSystem::stopBrowsing()
{
    _net.disconnect();
    _browsing = false;
}

void ClientNetSystem::startLogin(const Menu::Credentials &credentials)
{
    if (_browsing)
        stopBrowsing();
    _net.setCredentials(credentials.username, credentials.password, credentials.registerAccount);
    _registering = credentials.registerAccount;
    _loggedIn = false;
    _settingsRequested = false;
    _accountSettings.reset();
    _net.login(_host, _port);
    _loggingIn = true;
}

// Waits for the answer to the credentials, then opens the rooms or shows the error.
void ClientNetSystem::checkLogin(Registry &registry)
{
    const NetClient::State state = _net.getState();

    if (state == NetClient::State::Authenticating)
        return;
    // The network thread still runs: join it, or the next browse() would do nothing.
    _net.disconnect();
    _loggingIn = false;
    if (state == NetClient::State::LoggedIn) {
        // Sent once browse() starts the thread again, with the token of this login.
        _net.requestSettings();
        _loggedIn = true;
        _settingsRequested = true;
        // Changed before the login: the account settings replace them.
        _menu.takeSettingsToSave();
        // The player may have left the screen meanwhile.
        if (_menu.screen() == Menu::Screen::Login)
            _menu.showRooms(registry);
        return;
    }
    std::string status;

    if (std::optional<protocol::AuthResult> error = _net.getAuthError())
        status = std::string(_registering ? "Account creation failed: " : "Login failed: ") + authErrorToString(*error);
    else
        status = "Server unreachable at " + _host + ":" + std::to_string(_port);
    std::cout << "[client] " << status << std::endl;
    _menu.setStatus(registry, status);
}

void ClientNetSystem::startGame(Registry &registry, const Menu::JoinRequest &request)
{
    // connect() ne fait rien tant que le thread de la liste des rooms tourne.
    stopBrowsing();
    _menu.hide(registry);
    // The scene of the level is entered with the answer of the server: it tells the level of the room.
    _inLevel = false;
    _level.reset();
    _net.connect(_host, _port, request.roomId, request.level, request.rules);
    _connecting = true;
    std::cout << "[client] connecting to " << _host << ":" << _port << "..." << std::endl;
}

// Applies the settings of the account once logged in, then stores each change of the OPTIONS.
void ClientNetSystem::syncSettings(Registry &registry)
{
    while (std::optional<protocol::SettingsMsg> stored = _net.pollSettings()) {
        // The other answers confirm a save: the menu already shows those values, or newer ones.
        if (!_settingsRequested)
            continue;
        _settingsRequested = false;
        if (stored->settings) {
            _accountSettings = stored->settings;
            // Applied by the OptionsSystem, the window limited to the size of the screen.
            _menu.applySettings(registry, *stored->settings);
        } else {
            // First login of the account: it keeps the values of the menu, stored from now on.
            _accountSettings = _menu.storedSettings();
            _net.saveSettings(*_accountSettings);
        }
    }
    // Before the login, the changes stay in this client only.
    if (!_menu.takeSettingsToSave() || !_loggedIn)
        return;
    const protocol::Settings settings = _menu.storedSettings(_accountSettings.value_or(protocol::Settings{}));

    // Each step of a volume bar: the server only writes the account when it changes.
    if (settings != _accountSettings && _net.saveSettings(settings))
        _accountSettings = settings;
}

void ClientNetSystem::update(Registry &registry, Clock::Duration dt)
{
    updateDying(registry, dt);
    syncSettings(registry);
    if (_loggingIn) {
        checkLogin(registry);
        return;
    }
    updateScoreboard(registry, dt);
    if (!_connecting) {
        if (std::optional<Menu::Credentials> credentials = _menu.takeCredentials()) {
            startLogin(*credentials);
            return;
        }
        // The scoreboard and the options opened from the rooms keep the thread of the room list for their requests.
        if (_menu.onRoomsMenu())
            browseRooms(registry, dt);
        else if (_browsing)
            stopBrowsing();
        if (std::optional<Menu::JoinRequest> request = _menu.takeJoinRequest())
            startGame(registry, *request);
        return;
    }
    if (_menu.takeLeaveRequest()) {
        leaveGame(registry);
        return;
    }
    if (_net.getState() == NetClient::State::Disconnected) {
        std::string status;
        const std::optional<protocol::AuthResult> authError = _net.getAuthError();

        const std::optional<protocol::KickReason> kick = _net.getKickReason();

        if (kick == protocol::KickReason::Finished)
            status = "VICTORY! The Bydo empire is beaten";
        else if (kick)
            status = *kick == protocol::KickReason::Banned ? "You have been banned from the server"
                                                           : "You have been kicked from the room";
        else if (authError)
            status = std::string("Login failed: ") + authErrorToString(*authError);
        else if (std::optional<protocol::RefuseReason> reason = _net.getRefuseReason())
            status = std::string("Connection refused: ") + refuseReasonToString(*reason);
        else
            status = "Disconnected: server unreachable";
        std::cout << "[client] " << status << std::endl;
        // The network thread still runs: join it, or the next connect() would do nothing.
        _net.disconnect();
        _connecting = false;
        clearWorld(registry);
        _scenes.enterMenu(registry);
        // A login error or a ban is dealt with on the login screen, the rest from the room list.
        if (authError || kick == protocol::KickReason::Banned)
            _menu.showLogin(registry, status);
        else
            _menu.showRooms(registry, status);
        return;
    }
    while (std::optional<ServerMessage> msg = _net.poll())
        handleMessage(registry, *msg);
    syncNameTags(registry);
    if (!_inLevel) {
        if (std::optional<uint8_t> level = _net.getLevel()) {
            _scenes.enterLevel(registry, *level);
            _level = level;
            _inLevel = true;
            if (!_voice.start())
                std::cout << "[client] voice chat disabled" << std::endl;
        }
    }
    _menu.setRoom(_net.getRoomId(), _level);
    sendInput();
    sendVoice();
}

bool ClientNetSystem::paused() const
{
    return _menu.inGame() && (_menu.screen() != Menu::Screen::Hidden || _roomPaused);
}

// LEAVE GAME on the pause screen: tells the server, then back to the room list.
void ClientNetSystem::leaveGame(Registry &registry)
{
    _net.disconnect();
    _connecting = false;
    clearWorld(registry);
    _scenes.enterMenu(registry);
    std::cout << "[client] left the game" << std::endl;
    _menu.showRooms(registry);
}

// The look of the kind comes from entities.json (EntityLooks): a kind without one is not shown.
void ClientNetSystem::spawnEntity(Registry &registry, const protocol::EntitySpawnMsg &spawn)
{
    if (_world.count(spawn.entityId))
        return;   // already known (snapshot + broadcast can both announce it)
    const EntityLook *look = _looks.find(spawn.kind);

    if (!look)
        return;
    // A variant per network id: the color of a player ship is the one of its seat.
    const float y = look->y + look->rowStep * static_cast<float>(spawn.entityId % look->rows);
    EntityHandle entity = registry.createEntity();

    // The sprite centered on the hitbox of the server.
    const float x = spawn.x + look->offsetX;
    const float top = spawn.y + look->offsetY;

    registry.addComponent(entity, std::make_unique<Transform2D>(x, top, look->scale, look->scale));
    auto sprite = std::make_unique<Sprite>(look->sheet, look->x, y, look->w, look->h, look->layer);

    sprite->flipX = look->flipX;
    sprite->flipY = look->flipY;
    registry.addComponent(entity, std::move(sprite));
    auto snapshots = std::make_unique<NetSnapshots>();

    snapshots->push(_clock.latestTick(), x, top);
    registry.addComponent(entity, std::move(snapshots));
    if (look->frames > 1) {
        std::vector<AnimationFrame> frames;

        for (std::size_t i = 0; i < look->frames; ++i)
            frames.push_back({look->x + look->step * static_cast<float>(i), y, look->w, look->h});
        registry.addComponent(entity, std::make_unique<Animation>(std::move(frames), look->frameTime));
    }
    if (look->ship)
        registry.addComponent(entity, std::make_unique<ShipTilt>(top, look->x, look->step));
    // For the debug view (F3): where the server sees it.
    registry.addComponent(entity, std::make_unique<NetHitbox>(look->bodyW, look->bodyH, look->offsetX, look->offsetY,
                                                              look->bodyLayer, look->name, look->bodyParts));
    _world[spawn.entityId] = {entity, spawn.kind};
}

void ClientNetSystem::explode(Registry &registry, EntityHandle entity, protocol::EntityKind kind)
{
    const EntityLook *look = _looks.find(kind);

    if (!look || look->explosion == EntityLook::Explosion::None)
        return;
    const auto *transform = registry.getComponent<Transform2D>(entity);
    const auto *sprite = registry.getComponent<Sprite>(entity);

    if (!transform || !sprite)
        return;
    const float centerX = transform->x + sprite->srcW * transform->scaleX / 2.f;
    const float centerY = transform->y + sprite->srcH * transform->scaleY / 2.f;

    // Un Bydo sorti par la gauche est détruit hors de l'écran : pas d'explosion.
    if (centerX < 0.f)
        return;
    const ExplosionVisual &explosion = look->explosion == EntityLook::Explosion::Big ? _visuals.bigExplosion : _visuals.smallExplosion;

    spawnExplosion(registry, centerX, centerY, explosion, _visuals.explosionLayer);
    if (!explosion.sound.empty())
        _audio.play(explosion.sound, explosion.volume);
}

// The spawn of a missile does not say who fired it: it starts at the front of
// the ship that did, so the nearest ship is the shooter. Ours is louder.
void ClientNetSystem::playShot(Registry &registry, const protocol::EntitySpawnMsg &missile, const std::string &sound)
{
    const std::optional<uint8_t> self = _net.getPlayerId();
    std::optional<uint8_t> shooter;
    float best = 0.f;

    for (uint8_t id = 0; id < protocol::MAX_PLAYERS; ++id) {
        auto ship = _world.find(id);   // a ship has its seat as network id

        if (ship == _world.end() || !_looks.isShip(ship->second.second))
            continue;
        const auto *transform = registry.getComponent<Transform2D>(ship->second.first);

        if (!transform)
            continue;
        const float dx = missile.x - transform->x;
        const float dy = missile.y - transform->y;
        const float distance = dx * dx + dy * dy;

        if (!shooter || distance < best) {
            shooter = id;
            best = distance;
        }
    }
    _audio.play(sound, shooter && shooter == self ? _visuals.ownShotVolume : _visuals.otherShotVolume);
}

void ClientNetSystem::destroyEntity(Registry &registry, uint32_t id)
{
    auto it = _world.find(id);

    if (it == _world.end())
        return;
    // A ship goes right away (its name tag follows _world); the rest keeps flying until the display catches up.
    if (_looks.isShip(it->second.second)) {
        explode(registry, it->second.first, it->second.second);
        registry.destroyEntity(it->second.first);
    } else {
        _dying.push_back({it->second, static_cast<float>(InterpolationClock::DELAY_TICKS / InterpolationClock::TICKS_PER_SECOND)});
    }
    _world.erase(it);
}

void ClientNetSystem::applyWorldSync(Registry &registry, const std::vector<protocol::EntitySpawnMsg> &world)
{
    std::vector<uint32_t> known;

    known.reserve(_world.size());
    for (const auto &[id, entity] : _world)
        known.push_back(id);
    WorldSyncTracker::Fix fix = _worldSync.reconcile(world, known);

    // spawnEntity, not the EntitySpawn branch: a missed shot must not sound 5 seconds late.
    for (const protocol::EntitySpawnMsg &spawn : fix.spawn)
        spawnEntity(registry, spawn);
    // A ghost: no explosion, it was destroyed long ago on the server.
    for (uint32_t id : fix.remove) {
        auto it = _world.find(id);

        if (it == _world.end())
            continue;
        registry.destroyEntity(it->second.first);
        _world.erase(it);
    }
    if (!fix.spawn.empty() || !fix.remove.empty())
        std::cout << "[sync] " << fix.spawn.size() << " missed spawn(s), " << fix.remove.size()
                  << " missed destroy(s) fixed" << std::endl;
}

void ClientNetSystem::updateDying(Registry &registry, Clock::Duration dt)
{
    for (auto it = _dying.begin(); it != _dying.end();) {
        it->left -= dt.count();
        if (it->left > 0.f) {
            ++it;
            continue;
        }
        explode(registry, it->entity.first, it->entity.second);
        registry.destroyEntity(it->entity.first);
        it = _dying.erase(it);
    }
}

void ClientNetSystem::clearWorld(Registry &registry)
{
    for (const auto &[id, entity] : _world)
        registry.destroyEntity(entity.first);
    _world.clear();
    _worldSync.reset();
    for (const Dying &dying : _dying)
        registry.destroyEntity(dying.entity.first);
    _dying.clear();
    _clock.reset();
    _hud.clear(registry);
    for (const auto &[id, tag] : _tags)
        registry.destroyEntity(tag);
    _tags.clear();
    _names.fill("");
    _roomPaused = false;
    _chat.clear();
    _voice.stop();
    _menu.setRoom(std::nullopt);
}

EntityHandle ClientNetSystem::spawnNameTag(Registry &registry, EntityHandle ship, const std::string &name, bool self)
{
    EntityHandle entity = registry.createEntity();
    auto text = std::make_unique<Text>(name, _visuals.nameSize, _visuals.nameLayer);
    const Color &color = self ? _visuals.self : _visuals.other;

    text->font = _visuals.font;
    text->align = Text::Align::Center;
    text->r = color[0];
    text->g = color[1];
    text->b = color[2];
    text->a = _visuals.nameAlpha;
    // Placed above the ship by the NameTagSystem before it is drawn.
    registry.addComponent(entity, std::make_unique<Transform2D>(0.f, 0.f));
    registry.addComponent(entity, std::move(text));
    registry.addComponent(entity, std::make_unique<NameTag>(ship));
    return entity;
}

// A tag for every player ship whose name is known; a dead player has no ship, so no tag.
// The name of a player talking on the voice chat (this one included, while its microphone is sent)
// is shown as (( NAME )).
void ClientNetSystem::syncNameTags(Registry &registry)
{
    const std::optional<uint8_t> self = _net.getPlayerId();

    for (uint8_t id = 0; id < protocol::MAX_PLAYERS; ++id) {
        // The ship of a player has its seat as network id.
        auto ship = _world.find(id);
        const bool shown = ship != _world.end() && _looks.isShip(ship->second.second) && !_names[id].empty();
        const bool talking = id == self ? _voice.talking() : _voice.speaking(id);
        const std::string label = talking ? "(( " + _names[id] + " ))" : _names[id];
        auto tag = _tags.find(id);

        if (tag != _tags.end()) {
            const auto *text = registry.getComponent<Text>(tag->second);
            const auto *nameTag = registry.getComponent<NameTag>(tag->second);

            if (shown && text && nameTag && text->text == label && nameTag->target == ship->second.first)
                continue;
            registry.destroyEntity(tag->second);
            _tags.erase(tag);
        }
        if (shown)
            _tags[id] = spawnNameTag(registry, ship->second.first, label, id == self);
    }
}

void ClientNetSystem::handleMessage(Registry &registry, const ServerMessage &msg)
{
    using namespace protocol;

    // First: 50 a second for each player talking.
    if (auto voice = decode<VoiceFrameMsg>(msg.first, msg.second)) {
        _voice.onFrame(voice->playerId, voice->data);
    } else if (auto spawn = decode<EntitySpawnMsg>(msg.first, msg.second)) {
        // Before spawnEntity: a shot already known (sent twice) must not sound twice.
        const EntityLook *look = _looks.find(spawn->kind);

        if (look && !look->fireSound.empty() && !_world.count(spawn->entityId))
            playShot(registry, *spawn, look->fireSound);
        spawnEntity(registry, *spawn);
    } else if (auto change = decode<LevelChangeMsg>(msg.first, msg.second)) {
        // The boss is beaten: the room goes on with the next level (its map comes with the next spawns).
        _level = change->level;
        _scenes.enterLevel(registry, change->level);
    } else if (auto destroy = decode<EntityDestroyMsg>(msg.first, msg.second)) {
        destroyEntity(registry, destroy->entityId);
    } else if (auto sync = decode<WorldSyncMsg>(msg.first, msg.second)) {
        if (std::optional<std::vector<EntitySpawnMsg>> world = _worldSync.add(*sync))
            applyWorldSync(registry, *world);
    } else if (auto status = decode<GameStatusMsg>(msg.first, msg.second)) {
        _hud.setStatus(registry, *status, _net.getPlayerId());
        // The game over is over: the server starts the level again, its music too.
        if (_gameOver && !status->gameOver)
            _scenes.restartMusic();
        _gameOver = status->gameOver;
        _scenes.setBoss(status->boss > 0 && !status->gameOver);
        _names.fill("");
        _roomPaused = false;
        for (const PlayerStatus &player : status->players) {
            _names[player.playerId] = player.username;
            _roomPaused = _roomPaused || player.paused;
        }
    } else if (auto update = decode<EntityUpdateMsg>(msg.first, msg.second)) {
        _clock.onServerTick(update->serverTick);
        for (const EntityState &state : update->entities) {
            auto it = _world.find(state.entityId);
            if (it == _world.end())
                continue;
            const EntityLook *look = _looks.find(it->second.second);
            const float offsetX = look ? look->offsetX : 0.f;
            const float offsetY = look ? look->offsetY : 0.f;

            if (auto *snapshots = registry.getComponent<NetSnapshots>(it->second.first))
                snapshots->push(update->serverTick, state.x + offsetX, state.y + offsetY);
        }
    } else if (auto chat = decode<ChatMessageMsg>(msg.first, msg.second)) {
        // No username: an announcement of the server.
        std::cout << "[chat] " << (chat->username.empty() ? "[server]" : chat->username + ":")
                  << " " << chat->text << std::endl;
        _chat.push(std::move(chat->username), std::move(chat->text));
    } else if (auto left = decode<PlayerLeftMsg>(msg.first, msg.second)) {
        _voice.removePlayer(left->playerId);
    }
}

void ClientNetSystem::sendInput()
{
    using namespace protocol;

    if (_net.getState() != NetClient::State::Connected)
        return;
    uint8_t keys = 0;

    // Pause screen (or the options and the scoreboard opened from it): the whole room stops until it is closed.
    if (_menu.screen() != Menu::Screen::Hidden) {
        _net.send(PlayerInputMsg{_inputTick++, static_cast<uint8_t>(_menu.inGame() ? KEY_PAUSE : 0)});
        return;
    }
    // Typing in the chat: the keys are not for the ship (the game goes on).
    if (_chatBox.typing()) {
        _net.send(PlayerInputMsg{_inputTick++, keys});
        return;
    }
    if (_input.isActionDown(Action::MoveUp))    keys |= KEY_UP;
    if (_input.isActionDown(Action::MoveDown))  keys |= KEY_DOWN;
    if (_input.isActionDown(Action::MoveLeft))  keys |= KEY_LEFT;
    if (_input.isActionDown(Action::MoveRight)) keys |= KEY_RIGHT;
    if (_input.isActionDown(Action::Shoot))     keys |= KEY_SHOOT;
    _net.send(PlayerInputMsg{_inputTick++, keys});
}

void ClientNetSystem::sendVoice()
{
    const bool talking = _net.getState() == NetClient::State::Connected && _menu.screen() == Menu::Screen::Hidden
        && !_chatBox.typing() && _input.isActionDown(Action::Talk);

    _voice.setTalking(talking);
    _voice.setVolume(static_cast<float>(_menu.settings().voiceVolume) / 100.f);
    while (std::optional<std::vector<uint8_t>> frame = _voice.popEncoded())
        _net.sendVoice(*frame);
}

}
