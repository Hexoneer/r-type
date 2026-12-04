/*
** Core
** File description:
** Core
*/

#include "Core.hpp"
#include "UiSystem.hpp"
#ifdef RTYPE_SCRIPTING
#include "UiBindings.hpp"
#endif
#include "../Exception.hpp"
#include "AnimationSystem.hpp"
#include "../Chat/ChatSystem.hpp"
#include "../Console/ConsoleSystem.hpp"
#include "../Controls/Controls.hpp"
#include "RenderSystem.hpp"
#include "../Effects/NameTagSystem.hpp"
#include "../Hud/HitboxOverlay.hpp"
#include "../Hud/ProfilerOverlay.hpp"
#include "../Menu/LocalSettings.hpp"
#include "../Scene/Scenes.hpp"
#include "../Effects/ShipTiltSystem.hpp"
#include "../network/ClientNetSystem.hpp"
#include "../network/InterpolationSystem.hpp"
#include "../Starfield/StarfieldSystem.hpp"
#include "system/PauseSystem.hpp"
#ifdef RTYPE_SCRIPTING
#include "ScriptSystem.hpp"
#endif
#include <chrono>
#include <iostream>
#include <iterator>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

namespace {
    const char *const WINDOW_TITLE = "R-Type";
    const char *const SPRITES_DIR = "assets/sprites";
    const char *const FONTS_DIR = "assets/fonts";
    const char *const SOUNDS_DIR = "assets/sounds";          // musics (.mp3, .ogg)
    const char *const SFX_DIR = "assets/sounds/sfx";         // sound effects (.wav)
    // Entities: the "sprite" of each kind the server announces (the same file as the server).
    const char *const ENTITIES_FILE = "entities.json";
    const char *const VISUALS_FILE = "visuals.json";
    // Screens of the UI module (theme.json and one file per screen).
    const char *const UI_DIR = "ui";
    // OPTIONS values and last username, kept between two launches (next to the assets/ folder).
    const char *const SETTINGS_FILE = "client_settings.json";

    class QuitSystem : public ISystem {
        public:
            QuitSystem(Engine &engine, const RaylibRenderer &renderer, const Menu &menu)
                : _engine(engine), _renderer(renderer), _menu(menu) {}

            void update(Registry &, Clock::Duration) override
            {
                if (!_renderer.isOpen() || _menu.quitRequested())
                    _engine.stop();
            }

        private:
            Engine &_engine;
            const RaylibRenderer &_renderer;
            const Menu &_menu;
    };

    // The CONTROLS screen: the key pressed while it waits for one (Escape or the Back of the gamepad
    // cancels), then the keys of the menu given to the InputSystem, each move keeping its arrow.
    // After the MenuSystem, and only from the tick after the one the wait began: the Enter that
    // picked the action is not taken as its new key. The UiSystem is blocked meanwhile.
    class ControlsSystem : public ISystem {
        public:
            ControlsSystem(Menu &menu, InputSystem &input) : _menu(menu), _input(input) {}

            void update(Registry &registry, Clock::Duration) override
            {
                const bool waiting = _menu.waitingKey();

                if (waiting && _wasWaiting) {
                    if (_input.isActionPressed(Action::Back))
                        _menu.cancelBinding(registry);
                    else if (std::optional<Keyboard> key = _input.pressedKey())
                        _menu.bindKey(registry, *key);
                }
                _wasWaiting = waiting;
                if (_menu.takeControlsChanged())
                    apply();
            }

        private:
            void apply()
            {
                const Keyboard arrows[] = {Keyboard::Up, Keyboard::Down, Keyboard::Left, Keyboard::Right};
                const auto &keys = _menu.settings().keys;

                for (std::size_t i = 0; i < Menu::CONTROL_COUNT; ++i) {
                    std::vector<Keyboard> bound{keys[i]};

                    if (i < std::size(arrows))
                        bound.push_back(arrows[i]);
                    _input.setKeys(Menu::CONTROL_ACTIONS[i], std::move(bound));
                }
            }

            Menu &_menu;
            InputSystem &_input;
            bool _wasWaiting = false;
    };

    // Applies the OPTIONS screen to the sound and the window, and shows there a
    // fullscreen changed without it (F11).
    class OptionsSystem : public ISystem {
        public:
            OptionsSystem(Menu &menu, AudioSystem &audio, RaylibRenderer &renderer)
                : _menu(menu), _audio(audio), _renderer(renderer)
            {
                apply();
            }

            void update(Registry &registry, Clock::Duration) override
            {
                if (_menu.takeSettingsChanged())
                    apply();
                else
                    _menu.setFullscreen(registry, _renderer.isFullscreen());
            }

        private:
            void apply()
            {
                const Menu::Settings &settings = _menu.settings();
                const auto &sizes = _menu.windowSizes();
                const bool leavingFullscreen = !settings.fullscreen && _renderer.isFullscreen();

                _audio.setMusicVolume(static_cast<float>(settings.musicVolume) / 100.f);
                _audio.setSoundVolume(static_cast<float>(settings.soundVolume) / 100.f);
                _renderer.setColorFilter(settings.colorFilter);
                if (settings.fullscreen != _renderer.isFullscreen())
                    _renderer.toggleFullscreen();
                if (settings.fullscreen || settings.windowSize >= sizes.size())
                    return;
                if (settings.windowSize != _appliedSize || leavingFullscreen) {
                    _renderer.setWindowSize(sizes[settings.windowSize].first, sizes[settings.windowSize].second);
                    _appliedSize = settings.windowSize;
                }
            }

            Menu &_menu;
            AudioSystem &_audio;
            RaylibRenderer &_renderer;
            std::size_t _appliedSize = 0;   // the window opens at the first size
    };

    // Writes the settings file when the OPTIONS values or the logged-in account change. Before a
    // login the file is the only copy; after it, the account settings applied by the ClientNetSystem
    // end up here too, so the next launch starts with them.
    class LocalSettingsSystem : public ISystem {
        public:
            LocalSettingsSystem(const Menu &menu, const rtype::client::NetClient &net,
                                const rtype::client::ClientNetSystem &netSystem, LocalSettings::Data saved)
                : _menu(menu), _net(net), _netSystem(netSystem), _saved(std::move(saved)) {}

            void update(Registry &, Clock::Duration) override
            {
                LocalSettings::Data now;

                // The fields the menu does not show (master volume) stay as they were read.
                now.settings = _menu.storedSettings(_saved.settings.value_or(rtype::protocol::Settings{}));
                now.username = _netSystem.loggedIn() ? _net.getUsername() : _saved.username;
                if (now == _saved)
                    return;
                if (!LocalSettings::save(SETTINGS_FILE, now))
                    std::cerr << "[client] cannot write " << SETTINGS_FILE << std::endl;
                // Not retried on failure: the next change tries again.
                _saved = std::move(now);
            }

        private:
            const Menu &_menu;
            const rtype::client::NetClient &_net;
            const rtype::client::ClientNetSystem &_netSystem;
            LocalSettings::Data _saved;
    };

    // Window sizes offered by the options, the first one being the size of the game (visuals.json), the one
    // the window opens at; then the common ones above it.
    std::vector<std::pair<int, int>> windowSizes(const RaylibRenderer &renderer, int width, int height)
    {
        const std::pair<int, int> common[] = {{1600, 900}, {1920, 1080}, {2560, 1440}};
        std::vector<std::pair<int, int>> presets{{width, height}};

        for (const auto &size : common)
            if (size.first > width && size.second > height)
                presets.push_back(size);
        const auto [screenWidth, screenHeight] = renderer.screenSize();
        std::vector<std::pair<int, int>> sizes;

        for (const auto &size : presets) {
            const bool fits = screenWidth <= 0 || (size.first <= screenWidth && size.second <= screenHeight);

            if (fits || sizes.empty())
                sizes.push_back(size);
        }
        return sizes;
    }

    // F11: fullscreen. The game keeps its size, the renderer scales it to the screen.
    class FullscreenSystem : public ISystem {
        public:
            FullscreenSystem(RaylibRenderer &renderer, const InputSystem &input)
                : _renderer(renderer), _input(input) {}

            void update(Registry &, Clock::Duration) override
            {
                if (_input.isActionPressed(Action::Fullscreen))
                    _renderer.toggleFullscreen();
            }

        private:
            RaylibRenderer &_renderer;
            const InputSystem &_input;
    };
}

Core::Core(const std::string &host, uint16_t port)
    : _host(host), _port(port), _visuals(rtype::client::Visuals::load(VISUALS_FILE)),
      _renderer(_visuals.screenWidth, _visuals.screenHeight, WINDOW_TITLE), _menu(_ui)
{
    if (!_renderer.isOpen())
        throw CoreException("cannot open the window");
    RessourceManager &assets = _engine.assets();

    assets.registerDirectory(AssetType::Texture, SPRITES_DIR, {".gif", ".png"});
    assets.registerDirectory(AssetType::Font, FONTS_DIR, {".ttf"});
    // The .wav of sfx/ are sound effects, not musics: musics are .mp3 and .ogg only.
    assets.registerDirectory(AssetType::Music, SOUNDS_DIR, {".mp3", ".ogg"});
    assets.registerDirectory(AssetType::Sound, SFX_DIR, {".wav"});
    Scheduler &scheduler = _engine.scheduler();
    InputSystem &input = scheduler.add<InputSystem>(Phase::Input, _input);
    rtype::client::bindDefaultControls(input);
    // Phase::Render, but created first: the menu and the network play sounds through it.
    AudioSystem &audio = scheduler.add<AudioSystem>(Phase::Render, _audio, &assets);

    assets.preload(AssetType::Sound);   // no delay on the first shot
    // The screens of ui/: the UiSystem moves on them and draws them, the MenuSystem (after it) acts on their events.
    _ui.loadFolder(UI_DIR);
#ifdef RTYPE_SCRIPTING
    // The client scripts reach the same screens (Python module `ui`).
    UiBindings::bind(_ui);
#endif
    _ui.setMeasure([this, &assets](const std::string &font, const std::string &text, int size) {
        const std::string path = assets.has(AssetType::Font, font) ? assets.path(AssetType::Font, font) : "";

        return _renderer.measureText(path, text, static_cast<float>(size));
    });
    UiSystem &ui = scheduler.add<UiSystem>(Phase::Logic, _ui, input, rtype::client::uiControls(), [&audio](const std::string &sound, float volume) {
        audio.play(sound, volume);
    });
    // Also while the CONTROLS screen waits for a key: that key is for the action, not for the screen.
    ui.setBlocked([this]() { return _chatBox.typing() || _menu.waitingKey(); });
    scheduler.add<MenuSystem>(Phase::Logic, _menu, audio);
    scheduler.add<ControlsSystem>(Phase::Logic, _menu, input);
    // Terminal of the client for the admin accounts (sound, sprite, script), also reached from the chat with '/'.
    rtype::client::ConsoleSystem &console = scheduler.add<rtype::client::ConsoleSystem>(Phase::Logic, audio, assets, _net);
    console.start();
    // After the MenuSystem: it sees the chat still open on the Escape that closes it.
    scheduler.add<ChatSystem>(Phase::Logic, _chatBox, _chat, _net, console, _menu, input);
    // The real width of the glyphs: the caret right after the last character typed.
    _chatBox.setVisuals(_visuals);
    _chatBox.setMeasure([this, &assets](const std::string &font, const std::string &text, int size) {
        const std::string path = assets.has(AssetType::Font, font) ? assets.path(AssetType::Font, font) : "";

        return _renderer.measureText(path, text, static_cast<float>(size));
    });
    // Menu or level: their music and the systems that only run in a game. Changed by the ClientNetSystem.
    _scenes = std::make_unique<rtype::client::GameScenes>(scheduler, audio, assets);
    _menu.setWindowSizes(windowSizes(_renderer, _visuals.screenWidth, _visuals.screenHeight));
    // Before the OptionsSystem: the window opens with the size of the last launch.
    LocalSettings::Data local = LocalSettings::load(SETTINGS_FILE);
    if (local.settings)
        _menu.applySettings(_engine.registry(), *local.settings);
    _menu.setUsername(local.username);
    scheduler.add<OptionsSystem>(Phase::Logic, _menu, audio, _renderer);
    scheduler.add<FullscreenSystem>(Phase::Logic, _renderer, input);
    _hud.setVisuals(_visuals);
    StarfieldSystem &starfield = scheduler.add<StarfieldSystem>(Phase::Logic, static_cast<float>(_visuals.screenWidth),
                                                                static_cast<float>(_visuals.screenHeight), _visuals);
    starfield.spawn(_engine.registry());
    AnimationSystem &animations = scheduler.add<AnimationSystem>(Phase::Logic);
    // Scene systems: only run in the scenes that list their name in "systems" (scenes/*.json).
    ShipTiltSystem &shipTilt = scheduler.addSceneSystem<ShipTiltSystem>("ShipTilt", Phase::Logic, _visuals.tilt);
    _looks = rtype::client::EntityLooks::load(ENTITIES_FILE);
    _hud.setShip(_looks.ship());
    const rtype::client::ClientNetSystem &netSystem =
        scheduler.add<rtype::client::ClientNetSystem>(Phase::Net, _net, _netClock, _chat, _menu, _chatBox, _hud, audio, input, *_scenes, _looks, _visuals,
                                                      _host, _port);
    scheduler.add<LocalSettingsSystem>(Phase::Net, _menu, _net, netSystem, std::move(local));
    // Phase::Input, before them: what moves on our side stops with the room while a player has the pause open.
    scheduler.add<PauseSystem>(Phase::Input, scheduler, [&netSystem]() { return netSystem.paused(); },
                               std::vector<const ISystem *>{&starfield, &animations, &shipTilt});
#ifdef RTYPE_SCRIPTING
    scheduler.add<ScriptSystem>(Phase::Logic, rtype::client::ConsoleSystem::SCRIPTS_DIR);
#endif

    scheduler.addSceneSystem<rtype::client::InterpolationSystem>("Interpolation", Phase::Render, _netClock);
    scheduler.addSceneSystem<NameTagSystem>("NameTag", Phase::Render, _visuals.nameGap);   // after the ships moved, before they are drawn
    // F3: the profiler, and with it the hitboxes and the walls where the server sees them (after they moved).
    ProfilerOverlay &profiler = scheduler.add<ProfilerOverlay>(Phase::Logic, scheduler.profiler(), input);
    scheduler.add<HitboxOverlay>(Phase::Render, profiler, *_scenes, static_cast<float>(_visuals.screenWidth));
    scheduler.add<RenderSystem>(Phase::Render, _renderer, &assets);
    assets.preload(AssetType::Texture);   // après RenderSystem (qui fournit le loader) : évite le à-coup au premier affichage
    scheduler.add<QuitSystem>(Phase::Render, _engine, _renderer, _menu);
    // Every scene system is registered: the scene files can name them.
    _scenes->load();
    _menu.setLevels(_scenes->levelTitles());
    // The rules of a new room: the same rules.json as the server gives the values their meaning.
    try {
        _menu.setRules(rtype::rules::RuleSet::load(rtype::rules::RULES_FILE));
    } catch (const std::exception &e) {
        std::cerr << "[client] " << e.what() << ": new rooms get the rules of the server" << std::endl;
    }
    _scenes->enterMenu(_engine.registry());
    _menu.showMain(_engine.registry());
}

void Core::run()
{
    while (_engine.running()) {
        // Every frame, not every tick: the keys of a frame without a tick are not lost.
        _input.poll();
        _engine.step();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    _net.disconnect();
}
