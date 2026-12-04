/*
** Menu
** File description:
** Menu
*/

#include "Menu.hpp"
#include "KeyNames.hpp"
#include <algorithm>
#include <cctype>
#include <iterator>

namespace {
    constexpr int VOLUME_MAX = 100;
    constexpr int HINT_SIZE = 20;   // the hints of the room screen, smaller than the rows
    const char *const PODIUM_COLORS[] = {"gold", "silver", "bronze"};

    // The action names of ui/*.json (buttons, fields, sliders, choices), in the order of Menu::Kind.
    const char *const ACTION_NAMES[] = {
        "play", "quit", "username", "password", "login", "register", "quick_join", "new_room", "room", "back",
        "resume", "leave", "options", "music", "sound", "display", "window_size", "scoreboard", "level",
        "colorblind", "controls", "bind", "reset_controls", "voice", "difficulty", "rule", "start",
    };
    // Choices "rule_0"... of ui/rules.json: the rules shown, at most this many.
    constexpr std::size_t RULE_SLOTS = 9;
    const char *const CUSTOM_DIFFICULTY = "CUSTOM";

    // The modes of the COLOR BLIND choice, in the order of ColorFilter.
    const std::vector<std::string> COLORBLIND_CHOICES = {"OFF", "PROTANOPIA", "DEUTERANOPIA", "TRITANOPIA"};
    // On the CONTROLS screen, in the order of Menu::CONTROL_ACTIONS: the action, and its fixed gamepad buttons.
    const char *const CONTROL_LABELS[] = {"MOVE UP", "MOVE DOWN", "MOVE LEFT", "MOVE RIGHT", "SHOOT", "TALK"};
    const char *const CONTROL_PADS[] = {"D-PAD / STICK", "D-PAD / STICK", "D-PAD / STICK", "D-PAD / STICK", "A / X / RT", "-"};
    const char *const WAITING_STATUS = "Press a key  -  Esc to cancel";

    std::string twoDigits(uint32_t value)
    {
        return (value < 10 ? "0" : "") + std::to_string(value);
    }

    std::string upper(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::toupper(c); });
        return text;
    }

    // The screen of the UI module (ui/<name>.json) of each menu screen.
    const char *uiName(Menu::Screen screen)
    {
        switch (screen) {
            case Menu::Screen::Main:       return "main";
            case Menu::Screen::Login:      return "login";
            case Menu::Screen::Rooms:      return "rooms";
            case Menu::Screen::Levels:     return "levels";
            case Menu::Screen::Rules:      return "rules";
            case Menu::Screen::Pause:      return "pause";
            case Menu::Screen::Options:    return "options";
            case Menu::Screen::Controls:   return "controls";
            case Menu::Screen::Scoreboard: return "scoreboard";
            case Menu::Screen::Hidden:     return "ingame";
        }
        return "ingame";
    }
}

Menu::Menu(Ui &ui) : _ui(ui)
{
    using namespace rtype::protocol;

    // The same rules as the server, to say what to fix.
    _ui.setFilter("username", [](char c) { return isValidUsernameChar(c); });
    _ui.setFilter("password", [](char c) { return isValidPasswordChar(c); });
    _ui.setMaxLength("username", MAX_USERNAME_LENGTH);
    _ui.setMaxLength("password", MAX_PASSWORD_LENGTH);
    _ui.setText("username_rule", std::to_string(MIN_USERNAME_LENGTH) + "-" + std::to_string(MAX_USERNAME_LENGTH)
                                 + " LETTERS, DIGITS, _ -");
    _ui.setText("password_rule", std::to_string(MIN_PASSWORD_LENGTH) + " CHARACTERS MIN");
}

const char *Menu::actionOf(Kind kind)
{
    const auto index = static_cast<std::size_t>(kind);

    return index < std::size(ACTION_NAMES) ? ACTION_NAMES[index] : "";
}

void Menu::show(Registry &registry, Screen screen, const std::string &status)
{
    _screen = screen;
    _status = status;
    _waitingKey.reset();
    _selected = 0;
    _focusPending = true;
    buildOptions();
    render(registry);
}

void Menu::showMain(Registry &registry)
{
    show(registry, Screen::Main, "");
}

void Menu::showLogin(Registry &registry, const std::string &status)
{
    _screen = Screen::Login;
    _status = status;
    buildOptions();
    // Straight to the first thing left to do.
    _selected = _username.empty() ? 0 : _password.empty() ? 1 : 2;
    _focusPending = true;
    render(registry);
}

void Menu::showRooms(Registry &registry, const std::string &status)
{
    _rooms.clear();   // the list of the previous visit may be outdated
    show(registry, Screen::Rooms, status);
}

void Menu::showPause(Registry &registry)
{
    show(registry, Screen::Pause, "");
}

void Menu::showOptions(Registry &registry)
{
    if (_screen != Screen::Options)
        _optionsFrom = _screen;
    show(registry, Screen::Options, "");
}

void Menu::showScoreboard(Registry &registry)
{
    if (_screen != Screen::Scoreboard)
        _scoreboardFrom = _screen;
    // The scores of the last visit stay shown until the new ones come.
    _scoreboardRequested = true;
    show(registry, Screen::Scoreboard, "");
}

void Menu::hide(Registry &registry)
{
    show(registry, Screen::Hidden, "");
}

std::string Menu::levelTitle(uint8_t level) const
{
    return level < _levelTitles.size() ? _levelTitles[level] : "LEVEL " + std::to_string(level + 1);
}

void Menu::setScoreboard(Registry &registry, std::vector<rtype::protocol::ScoreEntry> scores)
{
    if (_scoresLoaded && scores == _scores)
        return;
    _scores = std::move(scores);
    _scoresLoaded = true;
    if (_screen == Screen::Scoreboard)
        render(registry);
}

bool Menu::takeScoreboardRequest()
{
    const bool requested = _scoreboardRequested;

    _scoreboardRequested = false;
    return requested;
}

// Back on a screen: the cursor on the option of this kind, if there is one.
void Menu::selectKind(Kind kind)
{
    auto it = std::find_if(_options.begin(), _options.end(), [kind](const Option &option) { return option.kind == kind; });

    if (it != _options.end())
        _selected = static_cast<std::size_t>(it - _options.begin());
    _focusPending = true;
}

bool Menu::onRoomsMenu() const
{
    return _screen == Screen::Rooms || _screen == Screen::Levels || _screen == Screen::Rules
        || ((_screen == Screen::Options || _screen == Screen::Controls) && _optionsFrom == Screen::Rooms)
        || (_screen == Screen::Scoreboard && _scoreboardFrom == Screen::Rooms);
}

bool Menu::inGame() const
{
    return _screen == Screen::Hidden || _screen == Screen::Pause
        || ((_screen == Screen::Options || _screen == Screen::Controls) && _optionsFrom == Screen::Pause)
        || (_screen == Screen::Scoreboard && _scoreboardFrom == Screen::Pause);
}

// A slider or a choice of the OPTIONS screen moved: applied by the OptionsSystem, saved.
void Menu::changeSetting(Registry &registry, const std::string &id, int value)
{
    if (id == "colorblind" && value >= 0 && value < static_cast<int>(ColorFilter::Count))
        _settings.colorFilter = static_cast<ColorFilter>(value);
    else if (id == "music")
        _settings.musicVolume = std::clamp(value, 0, VOLUME_MAX);
    else if (id == "sound")
        _settings.soundVolume = std::clamp(value, 0, VOLUME_MAX);
    else if (id == "voice")
        _settings.voiceVolume = std::clamp(value, 0, VOLUME_MAX);
    else if (id == "display")
        _settings.fullscreen = value == 1;
    else if (id == "window_size" && value >= 0 && static_cast<std::size_t>(value) < _windowSizes.size())
        _settings.windowSize = static_cast<std::size_t>(value);
    else
        return;
    _settingsChanged = true;
    _settingsToSave = true;
    render(registry);
}

void Menu::setFullscreen(Registry &registry, bool fullscreen)
{
    if (_settings.fullscreen == fullscreen)
        return;
    _settings.fullscreen = fullscreen;
    _settingsToSave = true;
    if (_screen == Screen::Options)
        render(registry);
}

bool Menu::takeSettingsChanged()
{
    const bool changed = _settingsChanged;

    _settingsChanged = false;
    return changed;
}

bool Menu::takeSettingsToSave()
{
    const bool toSave = _settingsToSave;

    _settingsToSave = false;
    return toSave;
}

rtype::protocol::Settings Menu::storedSettings(rtype::protocol::Settings base) const
{
    using namespace rtype::protocol;

    base.musicVolume = static_cast<uint8_t>(std::clamp(_settings.musicVolume, 0, static_cast<int>(MAX_VOLUME)));
    base.effectsVolume = static_cast<uint8_t>(std::clamp(_settings.soundVolume, 0, static_cast<int>(MAX_VOLUME)));
    base.voiceVolume = static_cast<uint8_t>(std::clamp(_settings.voiceVolume, 0, static_cast<int>(MAX_VOLUME)));
    base.fullscreen = _settings.fullscreen;
    base.colorblind = static_cast<uint8_t>(_settings.colorFilter);
    for (std::size_t i = 0; i < CONTROL_COUNT && i < base.keys.size(); ++i)
        base.keys[i] = static_cast<uint16_t>(_settings.keys[i]);
    if (_settings.windowSize < _windowSizes.size()) {
        base.width = static_cast<uint16_t>(std::clamp<int>(_windowSizes[_settings.windowSize].first, MIN_WINDOW_WIDTH, MAX_WINDOW_WIDTH));
        base.height = static_cast<uint16_t>(std::clamp<int>(_windowSizes[_settings.windowSize].second, MIN_WINDOW_HEIGHT, MAX_WINDOW_HEIGHT));
    }
    return base;
}

bool Menu::isReservedKey(Keyboard key)
{
    switch (key) {
        case Keyboard::Unknown:
        case Keyboard::Escape:        // back, pause
        case Keyboard::Enter:         // select, chat
        case Keyboard::NumpadEnter:
        case Keyboard::Up:            // the arrows always move
        case Keyboard::Down:
        case Keyboard::Left:
        case Keyboard::Right:
        case Keyboard::T:             // chat
        case Keyboard::F3:            // profiler
        case Keyboard::F11:           // fullscreen
            return true;
        default:
            return key >= Keyboard::Count;
    }
}

void Menu::bindKey(Registry &registry, Keyboard key)
{
    if (!_waitingKey)
        return;
    if (isReservedKey(key)) {
        setStatus(registry, keyName(key) + " is reserved  -  Esc to cancel");
        return;
    }
    const std::size_t control = *_waitingKey;

    // The action that had this key takes the old key of this one: no key does two things.
    for (Keyboard &other : _settings.keys)
        if (other == key)
            other = _settings.keys[control];
    _settings.keys[control] = key;
    _waitingKey.reset();
    _controlsChanged = true;
    _settingsToSave = true;
    _status.clear();
    render(registry);
}

void Menu::cancelBinding(Registry &registry)
{
    if (!_waitingKey)
        return;
    _waitingKey.reset();
    _status.clear();
    _sounds.push_back(Sound::Back);
    render(registry);
}

bool Menu::takeControlsChanged()
{
    const bool changed = _controlsChanged;

    _controlsChanged = false;
    return changed;
}

void Menu::setUsername(const std::string &username)
{
    _username.clear();
    for (char c : username) {
        if (_username.size() < rtype::protocol::MAX_USERNAME_LENGTH && rtype::protocol::isValidUsernameChar(c))
            _username.push_back(c);
    }
}

void Menu::applySettings(Registry &registry, const rtype::protocol::Settings &settings)
{
    _settings.musicVolume = std::clamp<int>(settings.musicVolume, 0, VOLUME_MAX);
    _settings.soundVolume = std::clamp<int>(settings.effectsVolume, 0, VOLUME_MAX);
    _settings.voiceVolume = std::clamp<int>(settings.voiceVolume, 0, VOLUME_MAX);
    _settings.fullscreen = settings.fullscreen;
    if (settings.colorblind < static_cast<uint8_t>(ColorFilter::Count))
        _settings.colorFilter = static_cast<ColorFilter>(settings.colorblind);
    std::array<Keyboard, CONTROL_COUNT> keys = DEFAULT_KEYS;
    std::array<bool, CONTROL_COUNT> picked{};

    for (std::size_t i = 0; i < CONTROL_COUNT && i < settings.keys.size(); ++i) {
        const auto key = static_cast<Keyboard>(settings.keys[i]);

        if (settings.keys[i] != 0 && !isReservedKey(key)) {
            keys[i] = key;
            picked[i] = true;
        }
    }
    // The talk key left to its default (an account saved before it) while the player gave V to
    // another action: it takes the first free letter, instead of resetting every key.
    const std::size_t talk = CONTROL_COUNT - 1;
    auto taken = [&keys, talk](Keyboard key) {
        for (std::size_t j = 0; j < talk; ++j)
            if (keys[j] == key)
                return true;
        return false;
    };
    if (!picked[talk] && taken(keys[talk])) {
        for (auto letter = static_cast<uint16_t>(Keyboard::A); letter <= static_cast<uint16_t>(Keyboard::Z); ++letter) {
            const auto key = static_cast<Keyboard>(letter);

            if (!isReservedKey(key) && !taken(key)) {
                keys[talk] = key;
                break;
            }
        }
    }
    for (std::size_t i = 0; i < CONTROL_COUNT; ++i)
        for (std::size_t j = i + 1; j < CONTROL_COUNT; ++j)
            if (keys[i] == keys[j])
                keys = DEFAULT_KEYS;
    if (keys != _settings.keys) {
        _settings.keys = keys;
        _controlsChanged = true;
    }

    _settings.windowSize = 0;
    for (std::size_t i = 0; i < _windowSizes.size(); ++i) {
        if (_windowSizes[i].first <= settings.width && _windowSizes[i].second <= settings.height)
            _settings.windowSize = i;
    }
    _settingsChanged = true;
    if (_screen == Screen::Options || _screen == Screen::Controls)
        render(registry);
}

void Menu::setRooms(Registry &registry, std::vector<rtype::protocol::RoomInfo> rooms)
{
    if (_screen != Screen::Rooms || rooms == _rooms)
        return;
    // Keep the cursor on the same option, its index may change with the list.
    if (std::optional<std::size_t> index = optionOf(_ui.focusedId(), _ui.focusedItem()))
        _selected = *index;
    std::optional<Option> current;

    if (_selected < _options.size())
        current = _options[_selected];
    _rooms = std::move(rooms);
    buildOptions();
    auto same = std::find_if(_options.begin(), _options.end(), [&current](const Option &option) {
        return current && option.kind == current->kind && option.roomId == current->roomId;
    });
    if (same != _options.end())
        _selected = static_cast<std::size_t>(same - _options.begin());
    else
        _selected = std::min(_selected, _options.size() - 1);
    _focusPending = true;
    render(registry);
}

void Menu::setStatus(Registry &registry, const std::string &status)
{
    if (_screen == Screen::Hidden || status == _status)
        return;
    _status = status;
    render(registry);
}

void Menu::activate(Registry &registry, const Option &option)
{
    switch (option.kind) {
        case Kind::Options:
            showOptions(registry);
            break;
        case Kind::Controls:
            show(registry, Screen::Controls, "");
            break;
        case Kind::Bind:
            _waitingKey = option.control;
            _status = WAITING_STATUS;
            render(registry);
            break;
        case Kind::ResetControls:
            _settings.keys = DEFAULT_KEYS;
            _controlsChanged = true;
            _settingsToSave = true;
            render(registry);
            break;
        case Kind::Scoreboard:
            showScoreboard(registry);
            break;
        case Kind::Play:
            showLogin(registry);
            break;
        case Kind::Password:
        case Kind::Login:
            submit(registry, false);
            break;
        case Kind::Register:
            submit(registry, true);
            break;
        case Kind::Quit:
            _quitRequested = true;
            break;
        case Kind::QuickJoin:
            // One click: any room with a free seat, or a new one at the first level.
            _joinRequest = JoinRequest{rtype::protocol::ANY_ROOM, 0};
            break;
        case Kind::NewRoom:
            if (freeRoomId())
                show(registry, Screen::Levels, "");
            else
                setStatus(registry, "Every room is already open");
            break;
        case Kind::Level:
            _newLevel = option.level;
            if (!_ruleSet.rules().empty()) {
                show(registry, Screen::Rules, "");
                break;
            }
            [[fallthrough]];
        case Kind::Start:
            // Checked again: a room may have opened while the level and the rules were picked.
            if (std::optional<uint32_t> id = freeRoomId())
                _joinRequest = JoinRequest{*id, _newLevel, _ruleValues};
            else
                setStatus(registry, "Every room is already open");
            break;
        case Kind::Room:
            if (option.players >= rtype::protocol::MAX_PLAYERS)
                setStatus(registry, "Room " + std::to_string(option.roomId) + " is full");
            else
                _joinRequest = JoinRequest{option.roomId, option.level};
            break;
        case Kind::Back:
            back(registry);
            break;
        case Kind::Resume:
            _sounds.push_back(Sound::Back);
            hide(registry);
            break;
        case Kind::Leave:
            _leaveRequested = true;
            break;
        default:   // the fields and the settings act as they change (handleUi)
            break;
    }
}

void Menu::back(Registry &registry)
{
    switch (_screen) {
        case Screen::Main:
            break;
        case Screen::Login:
            _sounds.push_back(Sound::Back);
            showMain(registry);
            break;
        case Screen::Rooms:
            _sounds.push_back(Sound::Back);
            showLogin(registry);
            break;
        case Screen::Levels:
            _sounds.push_back(Sound::Back);
            showRooms(registry);
            selectKind(Kind::NewRoom);
            render(registry);
            break;
        case Screen::Rules:
            // Back on the level picked.
            _sounds.push_back(Sound::Back);
            show(registry, Screen::Levels, "");
            _selected = std::min<std::size_t>(_newLevel, _options.empty() ? 0 : _options.size() - 1);
            _focusPending = true;
            render(registry);
            break;
        case Screen::Hidden:
            _sounds.push_back(Sound::Pause);
            showPause(registry);
            break;
        case Screen::Pause:
            _sounds.push_back(Sound::Back);
            hide(registry);
            break;
        case Screen::Options:
            _sounds.push_back(Sound::Back);
            if (_optionsFrom == Screen::Pause)
                showPause(registry);
            else if (_optionsFrom == Screen::Rooms)
                showRooms(registry);
            else
                showMain(registry);
            selectKind(Kind::Options);
            render(registry);
            break;
        case Screen::Controls:
            // Back to the options, which still go back where they were opened from.
            _sounds.push_back(Sound::Back);
            show(registry, Screen::Options, "");
            selectKind(Kind::Controls);
            render(registry);
            break;
        case Screen::Scoreboard:
            _sounds.push_back(Sound::Back);
            if (_scoreboardFrom == Screen::Pause)
                showPause(registry);
            else
                showRooms(registry);
            selectKind(Kind::Scoreboard);
            render(registry);
            break;
    }
}

std::vector<Menu::Sound> Menu::takeSounds()
{
    std::vector<Sound> sounds = std::move(_sounds);

    _sounds.clear();
    return sounds;
}

bool Menu::takeLeaveRequest()
{
    const bool leave = _leaveRequested;

    _leaveRequested = false;
    return leave;
}

// Checks what can be told without the server, then hands the credentials to it.
void Menu::submit(Registry &registry, bool registerAccount)
{
    using namespace rtype::protocol;

    std::string error;

    if (registerAccount) {
        // Same rules as the server, to say what to fix.
        if (_username.size() < MIN_USERNAME_LENGTH)
            error = "Username: " + std::to_string(MIN_USERNAME_LENGTH) + " characters minimum";
        else if (_password.size() < MIN_PASSWORD_LENGTH)
            error = "Password: " + std::to_string(MIN_PASSWORD_LENGTH) + " characters minimum";
    } else {
        // No account can have them: the server would refuse them the same way.
        if (_username.size() < MIN_USERNAME_LENGTH)
            error = "Login failed: unknown user";
        else if (_password.size() < MIN_PASSWORD_LENGTH)
            error = "Login failed: wrong password";
    }
    if (!error.empty()) {
        _status = error;
        _selected = _username.size() < MIN_USERNAME_LENGTH ? 0 : 1;
        _focusPending = true;
        render(registry);
        return;
    }
    _credentials = Credentials{_username, _password, registerAccount};
    _status = registerAccount ? "Creating the account..." : "Logging in...";
    render(registry);
}

std::optional<Menu::Credentials> Menu::takeCredentials()
{
    std::optional<Credentials> credentials = std::move(_credentials);

    _credentials.reset();
    return credentials;
}

std::optional<Menu::JoinRequest> Menu::takeJoinRequest()
{
    std::optional<JoinRequest> request = _joinRequest;

    _joinRequest.reset();
    return request;
}

void Menu::buildOptions()
{
    _options.clear();
    if (_screen == Screen::Main) {
        _options.push_back({Kind::Play});
        _options.push_back({Kind::Options});
        _options.push_back({Kind::Quit});
    } else if (_screen == Screen::Login) {
        _options.push_back({Kind::Username});
        _options.push_back({Kind::Password});
        _options.push_back({Kind::Login});
        _options.push_back({Kind::Register});
        _options.push_back({Kind::Back});
    } else if (_screen == Screen::Pause) {
        // Same order as the room screen: the scoreboard, then the options, before leaving.
        _options.push_back({Kind::Resume});
        _options.push_back({Kind::Scoreboard});
        _options.push_back({Kind::Options});
        _options.push_back({Kind::Leave});
    } else if (_screen == Screen::Options) {
        _options.push_back({Kind::MusicVolume});
        _options.push_back({Kind::SoundVolume});
        _options.push_back({Kind::VoiceVolume});
        _options.push_back({Kind::Display});
        _options.push_back({Kind::WindowSize});
        _options.push_back({Kind::Colorblind});
        _options.push_back({Kind::Controls});
        _options.push_back({Kind::Back});
    } else if (_screen == Screen::Controls) {
        for (std::size_t i = 0; i < CONTROL_COUNT; ++i) {
            Option option{Kind::Bind};

            option.control = i;
            _options.push_back(option);
        }
        _options.push_back({Kind::ResetControls});
        _options.push_back({Kind::Back});
    } else if (_screen == Screen::Scoreboard) {
        _options.push_back({Kind::Back});
    } else if (_screen == Screen::Rooms) {
        _options.push_back({Kind::QuickJoin});
        _options.push_back({Kind::NewRoom});
        _options.push_back({Kind::Scoreboard});
        _options.push_back({Kind::Options});
        for (const rtype::protocol::RoomInfo &room : _rooms)
            _options.push_back({Kind::Room, room.roomId, room.players, room.level, 0, room.preset});
        _options.push_back({Kind::Back});
    } else if (_screen == Screen::Levels) {
        for (std::size_t i = 0; i < _levelTitles.size() && i < rtype::protocol::MAX_LEVELS; ++i)
            _options.push_back({Kind::Level, 0, 0, static_cast<uint8_t>(i)});
        _options.push_back({Kind::Back});
    } else if (_screen == Screen::Rules) {
        _options.push_back({Kind::Difficulty});
        for (std::size_t i = 0; i < _ruleSet.rules().size() && i < RULE_SLOTS; ++i) {
            Option option{Kind::Rule};

            option.control = i;
            _options.push_back(option);
        }
        _options.push_back({Kind::Start});
        _options.push_back({Kind::Back});
    }
}

// Smallest id that is not open, like the server does for a quick join.
std::optional<uint32_t> Menu::freeRoomId() const
{
    for (uint32_t id = 0; id < rtype::protocol::MAX_ROOMS; ++id) {
        bool open = std::any_of(_rooms.begin(), _rooms.end(),
            [id](const rtype::protocol::RoomInfo &room) { return room.roomId == id; });

        if (!open)
            return id;
    }
    return std::nullopt;
}

bool Menu::isRowList(const std::string &id)
{
    return id == "rooms" || id == "levels" || id == "bindings";
}

// A row of the room, level or binding list is an option; the other widgets go by their action name.
std::optional<std::size_t> Menu::optionOf(const std::string &id, int item) const
{
    if (isRowList(id) && item >= 0 && static_cast<std::size_t>(item) < _options.size())
        return static_cast<std::size_t>(item);
    for (std::size_t i = 0; i < _options.size(); ++i) {
        const bool row = _screen == Screen::Rooms || (_screen == Screen::Levels && _options[i].kind == Kind::Level)
                      || (_screen == Screen::Controls && _options[i].kind == Kind::Bind);

        if (_options[i].kind == Kind::Rule) {
            if (id == ruleId(_options[i].control))
                return i;
            continue;
        }
        if (!row && id == actionOf(_options[i].kind))
            return i;
    }
    return std::nullopt;
}

void Menu::focusOption(std::size_t index)
{
    if (index >= _options.size())
        return;
    const Option &option = _options[index];

    if (_screen == Screen::Rooms)
        _ui.focus("rooms", static_cast<int>(index));
    else if (_screen == Screen::Levels && option.kind == Kind::Level)
        _ui.focus("levels", static_cast<int>(index));
    else if (_screen == Screen::Controls && option.kind == Kind::Bind)
        _ui.focus("bindings", static_cast<int>(index));
    else if (option.kind == Kind::Rule)
        _ui.focus(ruleId(option.control));
    else
        _ui.focus(actionOf(option.kind));
}

void Menu::handleUi(Registry &registry)
{
    for (const UiEvent &event : _ui.takeEvents()) {
        switch (event.kind) {
            case UiEvent::Kind::Back:
                back(registry);
                // The next events were for the screen that is gone.
                return;
            case UiEvent::Kind::Change:
                if (event.id == "username" || event.id == "password") {
                    _username = _ui.field("username");
                    _password = _ui.field("password");
                    _status.clear();
                    render(registry);
                } else if (_screen == Screen::Rules) {
                    changeRule(registry, event.id, event.value);
                } else {
                    changeSetting(registry, event.id, event.value);
                }
                break;
            case UiEvent::Kind::Action: {
                const bool row = isRowList(event.id);
                // A row, a button, or a field validated with the action of a button (the password: LOGIN).
                const std::optional<std::size_t> index = row ? optionOf(event.id, event.item) : optionOf(event.action, -1);

                if (!index)
                    break;
                _selected = *index;
                activate(registry, _options[*index]);
                return;
            }
        }
    }
}

void Menu::fillRooms()
{
    std::vector<UiListItem> rows;

    for (const Option &option : _options) {
        UiListItem row;

        switch (option.kind) {
            case Kind::Room: {
                const bool full = option.players >= rtype::protocol::MAX_PLAYERS;

                // The difficulty of its rules (rules.json), CUSTOM for rules picked one by one.
                const std::string rules = _ruleSet.presets().empty() && _ruleSet.rules().empty() ? "" : _ruleSet.presetName(option.preset);

                row.cells = {UiCell("ROOM " + twoDigits(option.roomId)), UiCell(levelTitle(option.level)), UiCell(rules),
                             UiCell::filled(option.players), UiCell(full ? "FULL" : "OPEN", full ? "full" : "on")};
                row.dim = full;
                break;
            }
            case Kind::QuickJoin:
                row.cells = {UiCell("QUICK JOIN"), UiCell(), UiCell("FIRST FREE SEAT", "dim", HINT_SIZE)};
                break;
            case Kind::NewRoom:
                row.cells = {UiCell("NEW ROOM"), UiCell(),
                             UiCell(freeRoomId() ? "OPENS ROOM " + twoDigits(*freeRoomId()) : "NO FREE ROOM", "dim", HINT_SIZE)};
                break;
            case Kind::Scoreboard:
                row.cells = {UiCell("SCOREBOARD"), UiCell(), UiCell("BEST SCORES OF THE ACCOUNTS", "dim", HINT_SIZE)};
                break;
            case Kind::Options:
                row.cells = {UiCell("OPTIONS"), UiCell(), UiCell("VOLUMES, DISPLAY, CONTROLS", "dim", HINT_SIZE)};
                break;
            default:
                row.cells = {UiCell("BACK")};
                break;
        }
        rows.push_back(std::move(row));
    }
    _ui.setItems("rooms", std::move(rows));
}

void Menu::fillLevels()
{
    std::vector<UiListItem> rows;

    for (const Option &option : _options)
        if (option.kind == Kind::Level)
            rows.push_back(UiListItem{{UiCell(levelTitle(option.level))}, "", false, false, true});
    _ui.setItems("levels", std::move(rows));
}

// The best score of each account, highest first; ours in the color of the selection.
void Menu::fillScores()
{
    std::vector<UiListItem> rows;

    for (std::size_t i = 0; i < _scores.size() && i < rtype::protocol::MAX_SCOREBOARD_ENTRIES; ++i) {
        const auto &[name, score] = _scores[i];
        const bool self = !_username.empty() && name == _username;
        const std::string color = self ? "selected" : "";

        rows.push_back(UiListItem{{UiCell("#" + std::to_string(i + 1), i < std::size(PODIUM_COLORS) ? PODIUM_COLORS[i] : ""),
                                   UiCell(self ? name + "  (YOU)" : name, color), UiCell(std::to_string(score), color)},
                                  "", false, self, false});
    }
    _ui.setItems("scores", std::move(rows));
    _ui.setVisible("scores_empty", _scores.empty());
    _ui.setText("scores_empty", _scoresLoaded ? "NO SCORE YET: FINISH A GAME TO ENTER THE BOARD" : "LOADING...");
}

// The key of each action, the one awaited in the color of the selection.
void Menu::fillControls()
{
    std::vector<UiListItem> rows;

    for (std::size_t i = 0; i < CONTROL_COUNT; ++i) {
        const bool waiting = _waitingKey == i;

        rows.push_back(UiListItem{{UiCell(CONTROL_LABELS[i]), UiCell(waiting ? "..." : keyName(_settings.keys[i]), waiting ? "selected" : ""),
                                   UiCell(CONTROL_PADS[i], "dim", HINT_SIZE)},
                                  "", false, waiting, true});
    }
    _ui.setItems("bindings", std::move(rows));
}

void Menu::setRules(rtype::rules::RuleSet rules)
{
    _ruleSet = std::move(rules);
    _ruleValues = _ruleSet.defaults();
    for (std::size_t i = 0; i < _ruleSet.presets().size(); ++i)
        if (_ruleSet.presets()[i].name == "NORMAL") {
            _ruleValues = _ruleSet.presetValues(i);
            break;
        }
}

std::string Menu::ruleId(std::size_t rule)
{
    return "rule_" + std::to_string(rule);
}

// The difficulty sets every rule at once; a rule changed by hand makes them CUSTOM (or the difficulty they match).
void Menu::changeRule(Registry &registry, const std::string &id, int value)
{
    const std::vector<rtype::rules::Rule> &rules = _ruleSet.rules();

    if (id == "difficulty") {
        if (value >= 0 && static_cast<std::size_t>(value) < _ruleSet.presets().size())
            _ruleValues = _ruleSet.presetValues(static_cast<std::size_t>(value));
    } else {
        for (std::size_t i = 0; i < rules.size() && i < RULE_SLOTS; ++i)
            if (id == ruleId(i) && value >= 0 && static_cast<std::size_t>(value) < rules[i].values.size())
                _ruleValues[i] = rules[i].values[static_cast<std::size_t>(value)];
    }
    render(registry);
}

void Menu::fillRules()
{
    const std::vector<rtype::rules::Rule> &rules = _ruleSet.rules();
    std::vector<std::string> difficulties;

    for (const rtype::rules::Preset &preset : _ruleSet.presets())
        difficulties.push_back(preset.name);
    const std::optional<std::size_t> preset = _ruleSet.presetOf(_ruleValues);

    // CUSTOM only shows while the rules are none of the difficulties.
    if (!preset)
        difficulties.push_back(CUSTOM_DIFFICULTY);
    _ui.setChoices("difficulty", difficulties, preset.value_or(difficulties.size() - 1));
    _ui.setEnabled("difficulty", !_ruleSet.presets().empty());
    for (std::size_t i = 0; i < RULE_SLOTS; ++i) {
        const bool shown = i < rules.size();

        _ui.setVisible(ruleId(i), shown);
        if (!shown)
            continue;
        _ui.setText(ruleId(i), rules[i].label);
        _ui.setChoices(ruleId(i), rules[i].texts, rules[i].indexOf(_ruleValues[i]).value_or(0));
    }
}

void Menu::render(Registry &registry)
{
    const std::string name = uiName(_screen);
    const bool same = _ui.current() == name;

    // Still on the screen: the option is the one the player moved to.
    if (same && !_focusPending) {
        if (std::optional<std::size_t> index = optionOf(_ui.focusedId(), _ui.focusedItem()))
            _selected = *index;
    }
    switch (_screen) {
        case Screen::Login:
            _ui.setField("username", _username);
            _ui.setField("password", _password);
            break;
        case Screen::Rooms:
            fillRooms();
            break;
        case Screen::Levels:
            fillLevels();
            break;
        case Screen::Scoreboard:
            fillScores();
            break;
        case Screen::Pause:
            _ui.setVisible("pause_room", _roomId.has_value());
            if (_roomId)
                _ui.setText("pause_room", "ROOM " + twoDigits(*_roomId) + (_level ? "  -  " + levelTitle(*_level) : ""));
            break;
        case Screen::Options: {
            std::vector<std::string> sizes;

            for (const auto &[width, height] : _windowSizes)
                sizes.push_back(std::to_string(width) + " x " + std::to_string(height));
            _ui.setValue("music", _settings.musicVolume);
            _ui.setValue("sound", _settings.soundVolume);
            _ui.setValue("voice", _settings.voiceVolume);
            _ui.setChoices("display", {"WINDOWED", "FULLSCREEN"}, _settings.fullscreen ? 1 : 0);
            _ui.setChoices("window_size", std::move(sizes), _settings.windowSize);
            // The fullscreen takes the size of the screen.
            _ui.setEnabled("window_size", !_settings.fullscreen && !_windowSizes.empty());
            _ui.setChoices("colorblind", COLORBLIND_CHOICES, static_cast<std::size_t>(_settings.colorFilter));
            break;
        }
        case Screen::Controls:
            fillControls();
            break;
        case Screen::Rules:
            fillRules();
            break;
        default:
            break;
    }
    _ui.setText("status", upper(_status));
    if (!same)
        _ui.show(name);
    // From the pause, the game stays behind: dimmed like under the pause.
    if (_screen == Screen::Options || _screen == Screen::Controls)
        _ui.setOverlay(_optionsFrom == Screen::Pause);
    else if (_screen == Screen::Scoreboard)
        _ui.setOverlay(_scoreboardFrom == Screen::Pause);
    if (!_options.empty())
        focusOption(std::min(_selected, _options.size() - 1));
    _focusPending = false;
    _ui.refresh(registry);
}
